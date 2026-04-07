/*
 * myshell.c — 主循环、内建命令、外部命令 fork/exec 与 I/O 重定向
 * Lab2：简易 Linux Shell
 */

#include "myshell.h"

#include <dirent.h>
#include <fcntl.h>
#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

static char g_shell_path[PATH_MAX];

/* ---------- 环境：为子进程构造带 parent= 的 envp ---------- */

static void free_envp(char **envp)
{
    char **p;

    if (envp == NULL)
        return;
    for (p = envp; *p != NULL; p++)
        free(*p);
    free(envp);
}

/*
 * 复制当前 environ，去掉已有 parent=，再追加 parent=<g_shell_path>
 */
static char **build_child_env(void)
{
    int n;
    int i;
    int j;
    char **newenv;
    char *parent_line;
    size_t plen;

    for (n = 0; environ[n] != NULL; n++)
        continue;

    newenv = malloc((size_t)(n + 2) * sizeof(char *));
    if (newenv == NULL)
        return NULL;

    plen = strlen("parent=") + strlen(g_shell_path) + 1;
    parent_line = malloc(plen);
    if (parent_line == NULL) {
        free(newenv);
        return NULL;
    }
    snprintf(parent_line, plen, "parent=%s", g_shell_path);

    j = 0;
    for (i = 0; i < n; i++) {
        if (strncmp(environ[i], "parent=", 7) == 0)
            continue;
        newenv[j] = strdup(environ[i]);
        if (newenv[j] == NULL) {
            free_envp(newenv);
            free(parent_line);
            return NULL;
        }
        j++;
    }
    newenv[j++] = parent_line;
    newenv[j] = NULL;
    return newenv;
}

/* ---------- 重定向辅助（内建：仅 stdout；外部：stdin+stdout） ---------- */

static int apply_stdout_redirect(const ParsedLine *pl, int *saved_fd)
{
    int fd;
    int flags;

    if (pl->outfile == NULL)
        return 0;

    flags = O_WRONLY | O_CREAT;
    if (pl->out_append)
        flags |= O_APPEND;
    else
        flags |= O_TRUNC;

    fd = open(pl->outfile, flags, 0666);
    if (fd < 0) {
        perror(pl->outfile);
        return -1;
    }
    *saved_fd = dup(STDOUT_FILENO);
    if (*saved_fd < 0) {
        perror("dup");
        close(fd);
        return -1;
    }
    if (dup2(fd, STDOUT_FILENO) < 0) {
        perror("dup2");
        close(fd);
        close(*saved_fd);
        return -1;
    }
    close(fd);
    return 0;
}

static void restore_stdout(int saved_fd)
{
    if (saved_fd >= 0) {
        dup2(saved_fd, STDOUT_FILENO);
        close(saved_fd);
    }
}

/* ---------- 内建命令 ---------- */

static int builtin_cd(char **argv, int argc)
{
    char cwd[PATH_MAX];

    if (argc > 2) {
        fprintf(stderr, "cd: 参数过多\n");
        return 1;
    }
    if (argc == 1) {
        if (getcwd(cwd, sizeof cwd) == NULL) {
            perror("getcwd");
            return 1;
        }
        printf("%s\n", cwd);
        return 0;
    }
    if (chdir(argv[1]) != 0) {
        fprintf(stderr, "cd: ");
        perror(argv[1]);
        return 1;
    }
    if (getcwd(cwd, sizeof cwd) == NULL) {
        perror("getcwd");
        return 1;
    }
    if (setenv("PWD", cwd, 1) != 0) {
        perror("setenv PWD");
        return 1;
    }
    return 0;
}

static void builtin_clr(void)
{
    /* ANSI 清屏并移动光标到左上角，避免依赖外部 clear 可执行文件 */
    printf("\033[2J\033[H");
    fflush(stdout);
}

static int builtin_dir(const char *path)
{
    DIR *dp;
    struct dirent *ep;

    dp = opendir(path);
    if (dp == NULL) {
        fprintf(stderr, "dir: ");
        perror(path);
        return 1;
    }
    while ((ep = readdir(dp)) != NULL)
        printf("%s\n", ep->d_name);
    closedir(dp);
    return 0;
}

static void builtin_environ(void)
{
    char **p;

    for (p = environ; *p != NULL; p++)
        printf("%s\n", *p);
}

static void builtin_echo(char **argv, int argc)
{
    int i;

    for (i = 1; i < argc; i++) {
        if (i > 1)
            putchar(' ');
        fputs(argv[i], stdout);
    }
    putchar('\n');
}

/* 从 g_shell_path 得到所在目录，拼接 /manual.txt */
static int manual_path(char *buf, size_t bufsz)
{
    const char *slash;
    size_t len;

    slash = strrchr(g_shell_path, '/');
    if (slash == NULL) {
        fprintf(stderr, "help: 无法解析 shell 路径\n");
        return -1;
    }
    len = (size_t)(slash - g_shell_path);
    if (len + strlen("/manual.txt") + 1 > bufsz)
        return -1;
    memcpy(buf, g_shell_path, len);
    buf[len] = '\0';
    strncat(buf, "/manual.txt", bufsz - strlen(buf) - 1);
    return 0;
}

/*
 * help：使用 more 显示手册；若 stdout 被重定向，子进程继承 dup2 后的 fd
 */
static int run_help_with_more(void)
{
    char manfile[PATH_MAX];
    pid_t pid;
    int st;

    if (manual_path(manfile, sizeof manfile) != 0)
        return 1;

    if (access(manfile, R_OK) != 0) {
        fprintf(stderr, "help: 找不到手册文件 %s\n", manfile);
        return 1;
    }

    pid = fork();
    if (pid < 0) {
        perror("fork");
        return 1;
    }
    if (pid == 0) {
        execlp("more", "more", manfile, (char *)NULL);
        perror("more");
        _exit(127);
    }
    if (waitpid(pid, &st, 0) < 0) {
        perror("waitpid");
        return 1;
    }
    return WIFEXITED(st) ? WEXITSTATUS(st) : 1;
}

/*
 * 暂停直到按 Enter。批处理模式下仍从控制终端读，而不是从批处理文件读。
 */
static void builtin_pause(void)
{
    FILE *in;
    int c;

    in = fopen("/dev/tty", "r");
    if (in == NULL)
        in = stdin;

    printf("按 Enter 继续...");
    fflush(stdout);
    while ((c = fgetc(in)) != EOF && c != '\n')
        continue;

    if (in != stdin)
        fclose(in);
}

static int is_builtin(const char *cmd)
{
    static const char *names[] = {
        "cd", "clr", "dir", "environ", "echo", "help", "pause", "quit"
    };
    size_t i;

    for (i = 0; i < sizeof names / sizeof names[0]; i++) {
        if (strcmp(cmd, names[i]) == 0)
            return 1;
    }
    return 0;
}

/*
 * 内建命令分发；dir/environ/echo/help 支持 stdout 重定向
 */
static int run_builtin(ParsedLine *pl, int *should_quit)
{
    char **argv = pl->tokens;
    int argc = pl->argc;
    const char *cmd = argv[0];
    int saved = -1;
    int r;

    *should_quit = 0;

    if (strcmp(cmd, "quit") == 0) {
        *should_quit = 1;
        return 0;
    }

    if (strcmp(cmd, "cd") == 0) {
        if (pl->infile != NULL || pl->outfile != NULL)
            fprintf(stderr, "cd: 忽略 I/O 重定向\n");
        return builtin_cd(argv, argc);
    }

    if (strcmp(cmd, "clr") == 0) {
        if (pl->infile != NULL || pl->outfile != NULL)
            fprintf(stderr, "clr: 忽略 I/O 重定向\n");
        builtin_clr();
        return 0;
    }

    if (strcmp(cmd, "pause") == 0) {
        if (pl->infile != NULL || pl->outfile != NULL)
            fprintf(stderr, "pause: 忽略 I/O 重定向\n");
        builtin_pause();
        return 0;
    }

    if (strcmp(cmd, "dir") == 0) {
        if (argc < 2) {
            fprintf(stderr, "dir: 需要目录参数\n");
            return 1;
        }
        if (pl->infile != NULL)
            fprintf(stderr, "dir: 忽略输入重定向\n");
        if (apply_stdout_redirect(pl, &saved) != 0)
            return 1;
        r = builtin_dir(argv[1]);
        restore_stdout(saved);
        return r;
    }

    if (strcmp(cmd, "environ") == 0) {
        if (pl->infile != NULL)
            fprintf(stderr, "environ: 忽略输入重定向\n");
        if (apply_stdout_redirect(pl, &saved) != 0)
            return 1;
        builtin_environ();
        restore_stdout(saved);
        return 0;
    }

    if (strcmp(cmd, "echo") == 0) {
        if (pl->infile != NULL)
            fprintf(stderr, "echo: 忽略输入重定向\n");
        if (apply_stdout_redirect(pl, &saved) != 0)
            return 1;
        builtin_echo(argv, argc);
        restore_stdout(saved);
        return 0;
    }

    if (strcmp(cmd, "help") == 0) {
        if (pl->infile != NULL)
            fprintf(stderr, "help: 忽略输入重定向\n");
        if (apply_stdout_redirect(pl, &saved) != 0)
            return 1;
        r = run_help_with_more();
        restore_stdout(saved);
        return r;
    }

    return 127;
}

/* ---------- 外部命令 ---------- */

static int run_external(const ParsedLine *pl)
{
    pid_t pid;
    int st;
    char **child_env;

    child_env = build_child_env();
    if (child_env == NULL) {
        fprintf(stderr, "内存不足\n");
        return 1;
    }

    pid = fork();
    if (pid < 0) {
        perror("fork");
        free_envp(child_env);
        return 1;
    }

    if (pid == 0) {
        int fd;

        if (pl->infile != NULL) {
            fd = open(pl->infile, O_RDONLY);
            if (fd < 0) {
                perror(pl->infile);
                _exit(1);
            }
            dup2(fd, STDIN_FILENO);
            close(fd);
        }
        if (pl->outfile != NULL) {
            int fl = O_WRONLY | O_CREAT;
            fl |= pl->out_append ? O_APPEND : O_TRUNC;
            fd = open(pl->outfile, fl, 0666);
            if (fd < 0) {
                perror(pl->outfile);
                _exit(1);
            }
            dup2(fd, STDOUT_FILENO);
            close(fd);
        }

        execvpe(pl->tokens[0], pl->tokens, child_env);
        perror(pl->tokens[0]);
        _exit(127);
    }

    free_envp(child_env);

    if (pl->background) {
        /* SIGCHLD 忽略时由系统自动回收；否则可能产生僵尸，已在 main 中忽略 */
        return 0;
    }

    if (waitpid(pid, &st, 0) < 0) {
        perror("waitpid");
        return 1;
    }
    if (WIFEXITED(st))
        return WEXITSTATUS(st);
    return 1;
}

static void print_prompt(void)
{
    char cwd[PATH_MAX];

    if (getcwd(cwd, sizeof cwd) != NULL)
        printf("%s> ", cwd);
    else
        printf("?> ");
    fflush(stdout);
}

static void shell_init(const char *argv0)
{
    char cwd[PATH_MAX];

    if (resolve_shell_path(argv0, g_shell_path, sizeof g_shell_path) != 0) {
        fprintf(stderr, "警告: 无法解析 shell 绝对路径，使用 argv[0]\n");
        strncpy(g_shell_path, argv0, sizeof g_shell_path - 1);
        g_shell_path[sizeof g_shell_path - 1] = '\0';
    }

    if (setenv("shell", g_shell_path, 1) != 0)
        perror("setenv shell");

    if (getcwd(cwd, sizeof cwd) != NULL) {
        if (setenv("PWD", cwd, 1) != 0)
            perror("setenv PWD");
    }

    /* 后台子进程结束后自动回收，避免僵尸进程 */
    if (signal(SIGCHLD, SIG_IGN) == SIG_ERR)
        perror("signal SIGCHLD");
}

static int execute_line(ParsedLine *pl)
{
    int should_quit = 0;
    int r;

    if (pl->parse_error) {
        fprintf(stderr, "命令语法错误：重定向不完整\n");
        return 0;
    }

    if (pl->argc == 0)
        return 0;

    if (is_builtin(pl->tokens[0])) {
        r = run_builtin(pl, &should_quit);
        if (should_quit)
            return -1;
        return r;
    }

    r = run_external(pl);
    return r;
}

int main(int argc, char **argv)
{
    FILE *in = stdin;
    int batch = 0;
    char linebuf[MAX_LINE];

    shell_init(argv[0]);

    if (argc >= 2) {
        in = fopen(argv[1], "r");
        if (in == NULL) {
            perror(argv[1]);
            return 1;
        }
        batch = 1;
    }

    while (1) {
        ParsedLine pl;

        if (!batch)
            print_prompt();

        if (read_command_line(in, linebuf, sizeof linebuf) != 0) {
            /* EOF */
            break;
        }

        parse_line(linebuf, &pl);
        if (execute_line(&pl) < 0)
            break;
    }

    if (batch && in != stdin)
        fclose(in);

    return 0;
}

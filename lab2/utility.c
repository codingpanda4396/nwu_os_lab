/*
 * utility.c — 读行、分词、重定向与后台解析、可执行路径解析
 */

#include "myshell.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int read_command_line(FILE *fp, char *buf, size_t bufsize)
{
    if (fgets(buf, (int)bufsize, fp) == NULL)
        return -1;
    return 0;
}

/* 去掉行尾换行与回车 */
static void chomp_line(char *s)
{
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == '\n' || s[n - 1] == '\r')) {
        s[n - 1] = '\0';
        n--;
    }
}

static int tokenize_inplace(char *line, char **tokens, int maxtok)
{
    int n = 0;
    char *p = line;

    while (*p && n < maxtok) {
        while (*p == ' ' || *p == '\t')
            p++;
        if (*p == '\0')
            break;
        tokens[n++] = p;
        while (*p && *p != ' ' && *p != '\t')
            p++;
        if (*p) {
            *p = '\0';
            p++;
        }
    }
    return n;
}

void parsed_line_free(ParsedLine *pl)
{
    (void)pl;
}

void parse_line(char *line, ParsedLine *pl)
{
    char *words[MAX_TOKENS];
    int wc;
    int i;
    int argc;

    memset(pl, 0, sizeof(*pl));

    chomp_line(line);

    /* 空行 */
    if (line[0] == '\0')
        return;

    wc = tokenize_inplace(line, words, MAX_TOKENS);
    if (wc == 0)
        return;

    /* 行尾 &：最后一个词为 & */
    if (wc > 0 && strcmp(words[wc - 1], "&") == 0) {
        pl->background = 1;
        wc--;
    }

    i = 0;
    argc = 0;
    while (i < wc) {
        if (strcmp(words[i], "<") == 0) {
            if (i + 1 >= wc) {
                pl->parse_error = 1;
                return;
            }
            pl->infile = words[i + 1];
            i += 2;
            continue;
        }
        if (strcmp(words[i], ">>") == 0) {
            if (i + 1 >= wc) {
                pl->parse_error = 1;
                return;
            }
            pl->outfile = words[i + 1];
            pl->out_append = 1;
            i += 2;
            continue;
        }
        if (strcmp(words[i], ">") == 0) {
            if (i + 1 >= wc) {
                pl->parse_error = 1;
                return;
            }
            pl->outfile = words[i + 1];
            pl->out_append = 0;
            i += 2;
            continue;
        }
        /* 保留 tokens[argc]==NULL，argc 最大为 MAX_TOKENS-1 */
        if (argc >= MAX_TOKENS - 1) {
            pl->parse_error = 1;
            return;
        }
        pl->tokens[argc++] = words[i];
        i++;
    }

    pl->tokens[argc] = NULL;
    pl->argc = argc;
}

int resolve_shell_path(const char *argv0, char *resolved, size_t resolved_sz)
{
    char tmp[PATH_MAX];
    char cwd[PATH_MAX];

    if (argv0 == NULL || resolved_sz == 0)
        return -1;

    if (argv0[0] == '/') {
        if (realpath(argv0, resolved) != NULL)
            return 0;
        return -1;
    }

    if (strchr(argv0, '/') != NULL) {
        /* 相对路径如 ./myshell */
        if (getcwd(cwd, sizeof cwd) == NULL)
            return -1;
        if (snprintf(tmp, sizeof tmp, "%s/%s", cwd, argv0) >= (int)sizeof tmp)
            return -1;
        if (realpath(tmp, resolved) != NULL)
            return 0;
        return -1;
    }

    /* 仅有文件名：依赖 PATH 查找（与 execvp 行为一致） */
    {
        char *path_env = getenv("PATH");
        char *dup;
        char *saveptr = NULL;
        char *dir;

        if (path_env == NULL)
            return -1;
        dup = strdup(path_env);
        if (dup == NULL)
            return -1;

        for (dir = strtok_r(dup, ":", &saveptr); dir != NULL;
             dir = strtok_r(NULL, ":", &saveptr)) {
            if (snprintf(tmp, sizeof tmp, "%s/%s", dir, argv0) >= (int)sizeof tmp)
                continue;
            if (access(tmp, X_OK) == 0 && realpath(tmp, resolved) != NULL) {
                free(dup);
                return 0;
            }
        }
        free(dup);
    }

    return -1;
}

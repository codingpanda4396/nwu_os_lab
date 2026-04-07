/*
 * myshell.h — 简易 Shell 接口与解析结果结构
 * Lab2：命令行解释器 myshell
 */

#ifndef MYSHELL_H
#define MYSHELL_H

#include <stdio.h>
#include <stddef.h>

#define MAX_LINE 4096
#define MAX_TOKENS 256

/* 单行命令解析结果 */
typedef struct {
    char *tokens[MAX_TOKENS]; /* 动态分配或指向行缓冲区内子串 */
    int argc;                 /* 重定向剥离后的参数个数 */
    char *infile;             /* stdin 重定向，可为 NULL */
    char *outfile;            /* stdout 重定向，可为 NULL */
    int out_append;           /* 1 表示 >>，0 表示 > */
    int background;           /* 行尾 & */
    int parse_error;          /* 非 0 表示解析失败 */
} ParsedLine;

/* 从 stdin 或 FILE* 读取一行（供交互/批处理共用） */
int read_command_line(FILE *fp, char *buf, size_t bufsize);

/* 将一行解析为 ParsedLine；line 会被改写（插入 \\0），tokens 指向 buf 内 */
void parse_line(char *line, ParsedLine *pl);

/* 将 argv[0] 解析为可执行文件的绝对路径，写入 resolved（长度 PATH_MAX） */
int resolve_shell_path(const char *argv0, char *resolved, size_t resolved_sz);

/* 释放 parse_line 中可能分配的辅助资源（当前实现主要使用单缓冲区，预留） */
void parsed_line_free(ParsedLine *pl);

#endif /* MYSHELL_H */

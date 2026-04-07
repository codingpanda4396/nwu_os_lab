#### 实验二：DEVELOPING A SHELL

#### 一、实验目的
1. 编写Linux命令解释程序shell；
2. 熟悉Linux shell有关系统调用；

#### 二、实验内容
The Shell or Command Line Interpreter is the fundamental User interface to an Operating System. Your first project is to write a simple shell - myshell - that has the following properties:

1. The shell must support the following internal commands:
    - `cd <directory>`：Change the current default directory to `<directory>`. If the `<directory>` argument is not present, report the current directory. If the directory does not exist an appropriate error should be reported. This command should also change the PWD environment variable.
    - `clr`：Clear the screen.
    - `dir <directory>`：List the contents of directory `<directory>`.
    - `environ`：List all the environment strings.
    - `echo <comment>`：Display `<comment>` on the display followed by a new line (multiple spaces/tabs may be reduced to a single space).
    - `help`：Display the user manual using the more filter.
    - `pause`：Pause operation of the shell until 'Enter' is pressed.
    - `quit`：Quit the shell.
    - The shell environment should contain `shell=<pathname>/myshell` where `<pathname>/myshell` is the full path for the shell executable (not a hardwired path back to your directory, but the one from which it was executed).

2. All other command line input is interpreted as program invocation, which should be done by the shell forking and execing the programs as its own child processes. The programs should be executed with an environment that contains the entry: `parent=<pathname>/myshell` where `<pathname>/myshell` is as described in ix. above.

3. The shell must be able to take its command line input from a file. That is, if the shell is invoked with a command line argument: `myshell batchfile` then batchfile is assumed to contain a set of command lines for the shell to process. When the end-of-file is reached, the shell should exit. Obviously, if the shell is invoked without a command line argument, it solicits input from the user via a prompt on the display.

4. The shell must support i/o-redirection on either or both stdin and/or stdout. That is, the command line `programname arg1 arg2 < inputfile > outputfile` will execute the program programname with arguments arg1 and arg2, the stdin FILE stream replaced by inputfile and the stdout FILE stream replaced by outputfile. stdout redirection should also be possible for the internal commands dir, environ, echo, & help. With output redirection, if the redirection character is `>` then the outputfile is created if it does not exist and truncated if it does. If the redirection token is `>>` then outputfile is created if it does not exist and appended to if it does.

5. The shell must support background execution of programs. An ampersand (`&`) at the end of the command line indicates that the shell should return to the command line prompt immediately after launching that program.

6. The command line prompt must contain the pathname of the current directory.

Note: You can assume that all command line arguments (including the redirection symbols, `<`, `>` `&` `>>` and the background execution symbol, `&`) will be delimited from other command line arguments by white space - one or more spaces and/or tabs (see the command line in 4. above).

#### 三、要求
1. 必须自己独立完成，若发现抄袭（从网上或其他同学）或雷同则取消本课程考试资格！
    - Design a simple command line shell that satisfies the above criteria and implement it on the specified UNIX platform.
    - Write a simple manual describing how to use the shell. The manual should contain enough detail for a beginner to UNIX to use it. For example, you should explain the concepts of I/O redirection, the program environment, and background program execution.
    - The source code MUST be extensively commented and appropriately structured to allow your peers to understand and easily maintain the code. Properly commented and laid out code is much easier to interpret, and it is in your interests to ensure that the person marking your project is able to understand your coding without having to perform mental gymnastics!
    - Details of submission procedures will be supplied well before the deadline.
    - In the instance shown above, the files in the submitted directory would be: makefile, myshell.c, utility.c, myshell.h

2. 撰写并提交实验报告。
3. 提供命令执行截图及简单说明。
4. 2026年4月21日12:00之前提交以上文档。


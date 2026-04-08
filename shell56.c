/*
 * file:        shell56.c
 * description: skeleton code for simple shell
 *
 * Peter Desnoyers, Northeastern CS5600 Fall 2025
 */

/* <> means don't check the local directory */ 
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <errno.h>
#include <stdbool.h>

/* " " means check the local directory */
#include "parser.h"

/* you'll need these includes later: */
#include <sys/types.h>
#include <sys/wait.h>
#include <signal.h>
#include <fcntl.h>
#include <limits.h>	/* PATH_MAX */

#define MAX_TOKENS 32

char *input_file = NULL;
char *output_file = NULL;
char qbuf[16];
int status = 0;

pid_t external_command_child(char **argv, int input_fd, int output_fd) {
    pid_t pid = fork();
    if (pid == 0) {
        signal(SIGINT, SIG_DFL);
        
        // set stdin to input file if exist
        if (input_file) {
            int fd = open(input_file, O_RDONLY);
            if (fd == -1) {
                fprintf(stderr, "%s: %s\n", input_file, strerror(errno));
                exit(1);
            }
            dup2(fd, 0);
            close(fd);
        } else if (input_fd != 0) {
            // set the stdin to pipe in
            dup2(input_fd, 0);
        }

        // set stdout to output file if exist
        if (output_file) {
            int fd = open(output_file, O_WRONLY | O_CREAT | O_TRUNC, 0666);
            if (fd == -1) {
                fprintf(stderr, "%s: %s\n", output_file, strerror(errno));
                exit(1);
            }
            dup2(fd, 1);
            close(fd);
        } else if (output_fd != 1) {
            // set the stdout to pipe out
            dup2(output_fd, 1);
        }

        execvp(argv[0], argv);
        fprintf(stderr, "%s: %s\n", argv[0], strerror(errno));
        exit(EXIT_FAILURE);
    }
    return pid;
}

int main(int argc, char **argv)
{
    bool interactive = isatty(STDIN_FILENO); /* see: man 3 isatty */
    FILE *fp = stdin;

    //STEP 1 ignore ^C
    if (interactive) {
        signal(SIGINT, SIG_IGN);
    }

    if (argc == 2) {
        interactive = false;
        fp = fopen(argv[1], "r");
        if (fp == NULL) {
            fprintf(stderr, "%s: %s\n", argv[1], strerror(errno));
            exit(EXIT_FAILURE); /* see: man 3 exit */
        }
    }
    if (argc > 2) {
        fprintf(stderr, "%s: too many arguments\n", argv[0]);
        exit(EXIT_FAILURE);
    }
    
    char line[1024], linebuf[1024];
    char *tokens[MAX_TOKENS];
    
    /* loop:
     *   if interactive: print prompt
     *   read line, break if end of file
     *   tokenize it
     *   print it out <-- your logic goes here
     */
    while (true) {
        if (interactive) {
            /* print prompt. flush stdout, since normally the tty driver doesn't
             * do this until it sees '\n'
             */
            printf("$ ");
            fflush(stdout);
        }

        /* see: man 3 fgets (fgets returns NULL on end of file)
         */
        if (!fgets(line, sizeof(line), fp)){
            break;
        }

        /* read a line, tokenize it, and print it out
         */
        int n_tokens = parse(line, MAX_TOKENS, tokens, linebuf, sizeof(linebuf));

        /* replace the code below with your shell. Since there's no exit command
         * yet, you'll need to exit with ^D (end-of-file)
         */

        if (n_tokens == 0) {
            continue;
        }

        if (strcmp(tokens[0], "cd") == 0){

            if (n_tokens > 2){
                fprintf(stderr, "cd: wrong number of arguments\n");
                status = 1;
                continue;
            }

            char *dir = NULL;

            if (n_tokens == 1){
                dir = getenv("HOME");
            }

            if (n_tokens == 2){
                dir = tokens[1];
            }

            if(chdir(dir) != 0){
                fprintf(stderr, "cd: %s\n", strerror(errno));
                status = 1;
            }

            continue;
        }

        else if (strcmp(tokens[0], "pwd") == 0){
            char cwd[PATH_MAX];
            getcwd(cwd, sizeof(cwd));
            printf("%s\n", cwd);
            continue;
        }

        else if (strcmp(tokens[0], "exit") == 0){
            if (n_tokens > 2) {
                fprintf(stderr, "exit: too many arguments\n");
                status = 1;
            }
            if (n_tokens == 1){
                exit(0);
            }
            else if (n_tokens == 2){
                exit(atoi(tokens[1]));
            }
        }

        else {
            char *cmds[4][MAX_TOKENS];
            int cmd_count = 0;
            int start = 0;

            //stripped the command out from pipe
            for (int i = 0; i <= n_tokens; i++) {
                if (i == n_tokens || (tokens[i] && strcmp(tokens[i], "|") == 0)) {
                    int arg_idx = 0;
                    for (int j = start; j < i; j++) {
                        if (tokens[j]) cmds[cmd_count][arg_idx++] = tokens[j];
                    }
                    cmds[cmd_count][arg_idx] = NULL;
                    cmd_count++;
                    start = i + 1;
                }
            }

            if (cmd_count > 4) {
                fprintf(stderr, "pipeline: too many stages (max 4)\n");
                status = 1;
                continue;
            }

            // construct pipe
            int pipefd[3][2]; 
            for (int i = 0; i < cmd_count - 1; i++) {
                if (pipe(pipefd[i]) == -1) {
                    fprintf(stderr, "pipe: %s\n", strerror(errno));
                    status = 1;
                    input_file = NULL;
                    output_file = NULL;
                }
            }

            pid_t pids[4];
            
            for (int i = 0; i < cmd_count; i++) {
                if (i == 0) {
                    int sign = 0;
                    for (int j = 0; cmds[i][j]; j++) {
                        // check for $?
                        if (strcmp(cmds[i][j], "$?") == 0) {
                            cmds[i][j] = qbuf;
                        } 
                        // check for <
                        else if (strcmp(cmds[i][j], "<") == 0) {
                            if (i + 1 >= n_tokens|| !cmds[i][j + 1] || strcmp(cmds[i][j + 1], "<") == 0 || strcmp(cmds[i][j + 1], ">") == 0){
                                fprintf(stderr, "redirection: weird input\n");
                                status = 1;
                                sign = 2;
                                input_file = NULL;
                                output_file = NULL;
                                break;
                            }
                            input_file = cmds[i][j+1];
                            cmds[i][j] = NULL;
                            cmds[i][j+1] = NULL;
                            sign++;
                            j++;
                        } 
                        //check for >
                        else if (strcmp(cmds[i][j], ">") == 0) {
                            if (i + 1 >= n_tokens|| !cmds[i][j + 1] || strcmp(cmds[i][j + 1], "<") == 0 || strcmp(cmds[i][j + 1], ">") == 0){
                                fprintf(stderr, "redirection: weird input\n");
                                status = 1;
                                sign = 2;
                                input_file = NULL;
                                output_file = NULL;
                                break;
                            }
                            output_file = cmds[i][j+1];
                            cmds[i][j] = NULL;
                            cmds[i][j+1] = NULL;
                            sign++;
                            j++;
                        }
                    }
                    // check if multiple > or < exist
                    if (sign > 1) {
                        continue;
                    }
                }

                //determine input source
                int in_fd;
                if (i == 0) {
                    in_fd = 0;
                } else {
                    in_fd = pipefd[i - 1][0];
                }

                //determine output destination
                int out_fd;
                if (i == cmd_count - 1) {
                    out_fd = 1;
                } else {
                    out_fd = pipefd[i][1];
                }

                //fork child
                pids[i] = external_command_child(cmds[i], in_fd, out_fd);
            }

            // close pipe
            for (int i = 0; i < cmd_count - 1; i++) {
                close(pipefd[i][0]);
                close(pipefd[i][1]);
            }

            // Wait for all child is done
            for (int i = 0; i < cmd_count; i++) {
                waitpid(pids[i], &status, 0);
            }
            sprintf(qbuf, "%d", WEXITSTATUS(status));
            
            //reset input/output file
            input_file = NULL;
            output_file = NULL;
        }
            
    }


    if (interactive)       /* make things pretty */
        printf("\n");  /* to see why, try deleting this and then quit with ^D */
    
    return 0;
}

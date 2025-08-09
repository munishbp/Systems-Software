#include <stdio.h>
#include <unistd.h>    // fork()
#include <stdlib.h>    // exit()
#include <inttypes.h>  // intmax_t
#include <sys/wait.h>  // wait()
#include <string.h>    // strcspn(), strtok
#include <errno.h>     // ECHILD
#include <fcntl.h>     // O_RDONLY, open

// Helper function to check for redirections without spaces
void check_no_space_redirections(char **args, int nargs, char **input_file, char **output_file) {
    for (int i = 0; i < nargs; i++) {
        if (args[i] == NULL) continue;

        // Check for >filename (output redirection without space)
        if (args[i][0] == '>') {
            *output_file = args[i] + 1;
            args[i] = NULL;
        }
        // Check for <filename (input redirection without space)
        else if (args[i][0] == '<') {
            *input_file = args[i] + 1;
            args[i] = NULL;
        }
    }
}

int main(void){
    const int BUFSIZE = 1024;
    char *buffer;
    char *commands[2];
    char *arguments[BUFSIZE];
    int pipefd[2], ncommands = 0, narguments, i = 0;
    char *input_file = NULL, *output_file = NULL;

    printf("$ ");
    buffer = malloc(sizeof(char) * BUFSIZE);

    if (!fgets(buffer, BUFSIZE, stdin)) {
        fprintf(stderr, "input error\n");
        exit(EXIT_SUCCESS);
    }
    buffer[strcspn(buffer, "\n")] = '\0';

    //handling empty inputs
    if (strlen(buffer) == 0) {
        free(buffer);
        exit(EXIT_SUCCESS);
    }

    for (commands[ncommands] = strtok(buffer, "|"); NULL != commands[ncommands]; commands[++ncommands] = strtok(NULL, "|"))
        ;

    //only 1 cmd so no piping
    if (ncommands == 1) {
        narguments = 0;
        for (arguments[narguments] = strtok(commands[0], " ");
             NULL != arguments[narguments];
             arguments[++narguments] = strtok(NULL, " "))
            ;

        //redirection handling with spaces
        for (int j = 0; j < narguments; j++) {
            if (arguments[j] && strcmp(arguments[j], "<") == 0) {
                input_file = arguments[j + 1];
                arguments[j] = NULL;
            } else if (arguments[j] && strcmp(arguments[j], ">") == 0) {
                output_file = arguments[j + 1];
                arguments[j] = NULL;
            }
        }

        // Check for redirections without spaces
        check_no_space_redirections(arguments, narguments, &input_file, &output_file);

        switch (fork()) {
            case -1:
                perror("fork");
                exit(EXIT_FAILURE);
            case 0:
                if (input_file) {
                    int fd = open(input_file, O_RDONLY);
                    if (fd < 0) {
                        perror("open");
                        _exit(EXIT_FAILURE);
                    }
                    dup2(fd, STDIN_FILENO);
                    close(fd);
                }
                if (output_file) {
                    int fd = open(output_file, O_WRONLY | O_CREAT | O_TRUNC, 0644);
                    if (fd < 0) {
                        perror("open");
                        _exit(EXIT_FAILURE);
                    }
                    dup2(fd, STDOUT_FILENO);
                    close(fd);
                }
                if (-1 == execvp(arguments[0], arguments)) {
                    perror("execvp");
                    _exit(EXIT_FAILURE);
                }
            default:
                wait(NULL);
        }
    }
    //piping cmds
    else {
        char *cmd1_input_file = NULL;
        char *cmd2_output_file = NULL;
        pid_t pid1, pid2;

        if (-1 == pipe(pipefd)) {
            perror("pipe");
            exit(EXIT_FAILURE);
        }

        // Parse first command
        narguments = 0;
        for (arguments[narguments] = strtok(commands[0], " ");
             NULL != arguments[narguments];
             arguments[++narguments] = strtok(NULL, " "))
            ;

        // Handle redirections for first command
        for (int j = 0; j < narguments; j++) {
            if (arguments[j] && strcmp(arguments[j], "<") == 0) {
                cmd1_input_file = arguments[j + 1];
                arguments[j] = NULL;
            }
        }

        // Check for redirections without spaces in first command
        check_no_space_redirections(arguments, narguments, &cmd1_input_file, NULL);

        // First command in pipe
        pid1 = fork();
        if (pid1 == -1) {
            perror("fork");
            exit(EXIT_FAILURE);
        } else if (pid1 == 0) {
            // Child process for first command
            if (cmd1_input_file) {
                int fd = open(cmd1_input_file, O_RDONLY);
                if (fd < 0) {
                    perror("open");
                    _exit(EXIT_FAILURE);
                }
                dup2(fd, STDIN_FILENO);
                close(fd);
            }

            close(pipefd[0]);  // Close read end
            dup2(pipefd[1], STDOUT_FILENO);
            close(pipefd[1]);

            if (-1 == execvp(arguments[0], arguments)) {
                perror("execvp");
                _exit(EXIT_FAILURE);
            }
        }

        // Parse second command
        narguments = 0;
        for (arguments[narguments] = strtok(commands[1], " ");
             NULL != arguments[narguments];
             arguments[++narguments] = strtok(NULL, " "))
            ;

        // Handle redirections for second command
        for (int j = 0; j < narguments; j++) {
            if (arguments[j] && strcmp(arguments[j], ">") == 0) {
                cmd2_output_file = arguments[j + 1];
                arguments[j] = NULL;
            }
        }

        // Check for redirections without spaces in second command
        check_no_space_redirections(arguments, narguments, NULL, &cmd2_output_file);

        // Second command in pipe
        pid2 = fork();
        if (pid2 == -1) {
            perror("fork");
            exit(EXIT_FAILURE);
        } else if (pid2 == 0) {
            // Child process for second command
            close(pipefd[1]);  // Close write end
            dup2(pipefd[0], STDIN_FILENO);
            close(pipefd[0]);

            if (cmd2_output_file) {
                int fd = open(cmd2_output_file, O_WRONLY | O_CREAT | O_TRUNC, 0644);
                if (fd < 0) {
                    perror("open");
                    _exit(EXIT_FAILURE);
                }
                dup2(fd, STDOUT_FILENO);
                close(fd);
            }

            if (-1 == execvp(arguments[0], arguments)) {
                perror("execvp");
                _exit(EXIT_FAILURE);
            }
        }

        // Parent process
        close(pipefd[0]);
        close(pipefd[1]);

        // Wait for both children
        waitpid(pid1, NULL, 0);
        waitpid(pid2, NULL, 0);
    }

    free(buffer);
    exit(EXIT_SUCCESS);
}
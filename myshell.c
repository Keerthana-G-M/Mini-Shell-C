#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <sys/wait.h>
#include <fcntl.h>

#define TOKEN_BUFSIZE 64
#define TOKEN_DELIMITERS " \t\r\n\a"

// Built-in commands declarations
int shell_cd(char **args);
int shell_help(char **args);
int shell_exit(char **args);

// List of built-in commands
char *builtin_str[] = {
    "cd",
    "help",
    "exit"
};

int (*builtin_func[]) (char **) = {
    &shell_cd,
    &shell_help,
    &shell_exit
};

int num_builtins() {
    return sizeof(builtin_str) / sizeof(char *);
}

int shell_cd(char **args) {
    if (args[1] == NULL) {
        fprintf(stderr, "shell: expected argument to \"cd\"\n");
    } else {
        if (chdir(args[1]) != 0) {
            perror("shell");
        }
    }
    return 1;
}

int shell_help(char **args) {
    printf("Keerthana's MiniShell\n");
    printf("Built-in commands:\n");

    for (int i = 0; i < num_builtins(); i++) {
        printf("  %s\n", builtin_str[i]);
    }

    printf("Use man command for more information on other commands.\n");
    return 1;
}

int shell_exit(char **args) {
    return 0;
}

// Function to read a line
char *shell_read_line(void) {
    char *line = NULL;
    size_t bufsize = 0;
    getline(&line, &bufsize, stdin);
    return line;
}

// Function to split line into tokens
char **shell_split_line(char *line) {
    int bufsize = TOKEN_BUFSIZE;
    int position = 0;
    char **tokens = malloc(bufsize * sizeof(char*));
    char *token;

    if (!tokens) {
        fprintf(stderr, "shell: allocation error\n");
        exit(EXIT_FAILURE);
    }

    token = strtok(line, TOKEN_DELIMITERS);
    while (token != NULL) {
        tokens[position++] = token;

        if (position >= bufsize) {
            bufsize += TOKEN_BUFSIZE;
            tokens = realloc(tokens, bufsize * sizeof(char*));
            if (!tokens) {
                fprintf(stderr, "shell: allocation error\n");
                exit(EXIT_FAILURE);
            }
        }

        token = strtok(NULL, TOKEN_DELIMITERS);
    }
    tokens[position] = NULL;
    return tokens;
}

// Execute non-piped command with optional redirection
int shell_execute_command(char **args) {
    if (args[0] == NULL) return 1;

    for (int i = 0; i < num_builtins(); i++) {
        if (strcmp(args[0], builtin_str[i]) == 0) {
            return (*builtin_func[i])(args);
        }
    }

    pid_t pid = fork();
    if (pid == 0) {
        // Child process
        // Check for redirection
        for (int i = 0; args[i] != NULL; i++) {
            if (strcmp(args[i], ">") == 0) {
                int fd = open(args[i+1], O_WRONLY | O_CREAT | O_TRUNC, 0644);
                if (fd < 0) {
                    perror("shell");
                    exit(EXIT_FAILURE);
                }
                dup2(fd, STDOUT_FILENO);
                args[i] = NULL;
                break;
            }
        }

        if (execvp(args[0], args) == -1) {
            perror("shell");
        }
        exit(EXIT_FAILURE);
    } else if (pid < 0) {
        perror("shell");
    } else {
        int status;
        waitpid(pid, &status, 0);
    }

    return 1;
}

// Execute piped commands
int shell_execute_piped(char **args) {
    int pipe_pos = -1;

    // Locate |
    for (int i = 0; args[i] != NULL; i++) {
        if (strcmp(args[i], "|") == 0) {
            pipe_pos = i;
            break;
        }
    }

    if (pipe_pos == -1) return shell_execute_command(args);

    args[pipe_pos] = NULL;
    char **left = args;
    char **right = &args[pipe_pos + 1];

    int pipefd[2];
    pipe(pipefd);
    pid_t p1 = fork();

    if (p1 == 0) {
        // Left child process
        dup2(pipefd[1], STDOUT_FILENO);
        close(pipefd[0]);
        close(pipefd[1]);
        if (execvp(left[0], left) == -1) {
            perror("shell");
            exit(EXIT_FAILURE);
        }
    }

    pid_t p2 = fork();
    if (p2 == 0) {
        // Right child process
        dup2(pipefd[0], STDIN_FILENO);
        close(pipefd[1]);
        close(pipefd[0]);
        if (execvp(right[0], right) == -1) {
            perror("shell");
            exit(EXIT_FAILURE);
        }
    }

    // Parent
    close(pipefd[0]);
    close(pipefd[1]);
    waitpid(p1, NULL, 0);
    waitpid(p2, NULL, 0);
    return 1;
}

void shell_loop(void) {
    char *line;
    char **args;
    int status;

    do {
        printf("mini-shell> ");
        line = shell_read_line();
        args = shell_split_line(line);
        status = shell_execute_piped(args);

        free(line);
        free(args);
    } while (status);
}

int main(int argc, char **argv) {
    shell_loop();
    return EXIT_SUCCESS;
}

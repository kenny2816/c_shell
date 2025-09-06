#include <sys/types.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

void run_shell(void);
char* read_args(void);
char** parse(char*);
int execute(char**);
int runprog(char**, int, char*, int);

void run_shell() {
  char** args;
  int status = 1;
  char* line;

  do {
    printf("> ");
    line = read_args();
    args = parse(line);
    status = execute(args);
    free(line);
    free(args);
  } while (status);
}

char* read_args() {
  int chars_read;
  char* line = NULL;
  size_t len;

  if ((chars_read = getline(&line, &len, stdin)) < 0) {
    perror("getline");
    exit(1);
  }
    
  line[chars_read - 1] = '\0';
  return line;
}

char** parse(char* line) {
  int argmax = 32;
  int argnum = 0;
  char** args = malloc(argmax * sizeof(char*));
  char* tok;

  if (!args) {
    perror("parse malloc error");
    exit(1);
  }

  tok = strtok(line, " \t\r\n\a");
  while (tok != NULL) {
    args[argnum] = tok;
    argnum++;
    
    if (argnum >= argmax) {
      argmax *= 2;
      args = realloc(args, argmax * sizeof(char*));
      if (!args) {
        perror("parse realloc error");
        exit(1);
      }
    }
    
    tok = strtok(NULL, " \t\r\n\a");
  }
  args[argnum] = NULL;
  return args;
}

int runprog(char** args, int input_fd, char* outfile, int append) {
  pid_t pid;
  pid_t wpid;
  int status;

  pid = fork();
  if (pid == 0) {
    if (input_fd < 0) {
      if (dup2(input_fd, STDIN_FILENO) < 0) {
        perror("dup2 input");
        exit(2);
      }
      close(input_fd);
    }

    if (outfile != NULL) {
      int output_fd;
      int flags = O_WRONLY | O_CREAT;
      if (append) {
        flags |= O_APPEND;
      } else {
        flags |= O_TRUNC;
      }
      output_fd = open(outfile, flags, 0644);
      if (output_fd < 0) {
        perror("open output error");
        exit(2);
      }
      if (dup2(output_fd, STDOUT_FILENO) < 0) {
        perror("dup2 output error");
        exit(2);
      }
      close(output_fd);
    }

    if (execvp(args[0], args) < 0) {
      perror("execution error");
    }
    exit(2);
  } else if (pid < 0) {
    perror("fork error");
    exit(2);
  } else {
    do {
      wpid = waitpid(pid, &status, WUNTRACED);
    } while (!WIFEXITED(status) && !WIFSIGNALED(status));
  }
  return 1;
}

int execute(char** args) {
  if (args[0] == NULL) {
    return 1;
  }

  if (strcmp(args[0], "cd") == 0) {
    if (args[1] == NULL) {
      fprintf(stderr, "expected argument after cd\n");
    } else if (chdir(args[1]) != 0) {
      perror("cd");
    }
    return 1;
  } else if (strcmp(args[0], "exit") == 0) {
    return 0;
  }

  int input_fd = -1;
  char* outfile = NULL;
  int append = 0;
  int i = 0;
  char** new_args = malloc(sizeof(char*) * (strlen(args[0]) + 1));
  int new_argc = 0;

  if (!new_args) {
    perror("new_args malloc error");
    exit(1);
  }

  while (args[i] != NULL) {
    if (strcmp(args[i], "<") == 0) {
      if (args[i + 1] == NULL) {
        fprintf(stderr, "missing input file after <\n");
        free(new_args);
        return 1;
      }
      input_fd = open(args[i + 1], O_RDONLY);
      if (input_fd == -1) {
        perror("open input");
        free(new_args);
        return 1;
      }
      i += 2;
    } else if (strcmp(args[i], ">") == 0) {
      if (args[i + 1] == NULL) {
        fprintf(stderr, "missing output file after >\n");
        free(new_args);
        return 1;
      }
      outfile = args[i + 1];
      append = 0;
      i += 2;
    } else if (strcmp(args[i], ">>") == 0) {
      if (args[i + 1] == NULL) {
        fprintf(stderr, "missing output file after >>\n");
        free(new_args);
        return 1;
      }
      outfile = args[i + 1];
      append = 1;
      i += 2;
    } else {
      new_args[new_argc] = args[i];
      new_argc++;
      i++;
    }
  }
  new_args[new_argc] = NULL;

  int status = runprog(new_args, input_fd, outfile, append);

  if (input_fd != -1) {
    close(input_fd);
  }
  free(new_args);
  return status;
}

int main(int argc, char** argv) {
  run_shell();
  return 0;
}

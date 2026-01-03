#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <sys/stat.h>
#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>
#define IN 1
#define OUT 0
#define MAX_CHARS 81

//list directories
void listdir(const char *name, int indent) {
    DIR *dir;
    struct dirent *entry;
    struct stat st;
    char path[1024];

    dir = opendir(name);
    if(!dir){
        perror("opendir");
        return;
    }

    while((entry = readdir(dir)) != NULL){
        if(strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0){
            continue;
        }

        snprintf(path, sizeof(path), "%s/%s", name, entry->d_name);

        if(stat(path, &st) == -1){
            perror("stat");
            continue;
        }

        if(S_ISDIR(st.st_mode)){
            printf("%*s[%s]\n", indent, "", entry->d_name);
            listdir(path, indent + 2);
        }else{
            printf("%*s- %s\n", indent, "", entry->d_name);
        }
    }

    closedir(dir);
}

//print file contents
void cat(char* filename) {
    FILE* fp;
    //read file
    fp = fopen(filename, "r");

    if(fp == NULL){
        printf("error\n");
        exit(1);
    }
    
    //print file contents
    char line[256]={0};
    char* ptr;
    while(fgets(line,256,fp)){
        ptr = strchr(line, '\n');
        if(ptr != NULL){
            *ptr = '\0';
        }
        puts(line);
    }

    fclose(fp);
}

//change directory to path
void cd(char* path) {
    if(!path){
        printf("error: missing path\n");
        return;
    }
    if(chdir(path) != 0){
        perror("cd");
    }
}

//clear
void cls() {
    system("clear");
}

//copy directory
void copy(char* file1, char* file2) {
    FILE *f1;
    FILE *f2;
    char contents[MAX_CHARS];

    if (!file1 || !file2) {
        printf("error: missing file\n");
        return;
    }

    f1 = fopen(file1, "rb");
    if (!f1) {
        perror("error: missing file\n");
        fclose(f1);
        return;
    }

    f2 = fopen(file2, "wb");
    if (!f2) {
        perror("error: missing file\n");
        fclose(f2);
        return;
    }

    int size;
    while((size = fread(contents, 1, sizeof(contents), f1)) > 0){
        fwrite(contents, 1, size, f2);
    }

    fclose(f1);
    fclose(f2);
}

//echo
void echo(char** cmd) {
    int k = 0;
    while(cmd[++k]){
        for(int i = 0; i < strlen(cmd[k]); i++){
            printf("%c", cmd[k][i]);
        }
        printf(" ");
    }
    printf("\n");
}


//execute file
void exec_cmd(char* path, char** cmd) {
    if(!path){
        printf("error: missing path\n");
        return;
    }
    execvp(path, cmd);
    perror("exec");
}

//help
void help() {
    printf("commands:\n");
    printf("cat *file name* : print file contents\n");
    printf("cd *path* : change current directory to specified path\n");
    printf("cls : clear screen\n");
    printf("copy *file1* *file2* : copy file1 to file2\n");
    printf("echo *text* : echo command\n");
    printf("exec *file.exe* : execute a exe file\n");
    printf("dir *path* : show files in a directory\n");
    printf("mkdir *directory name* : make a new directory\n");
    printf("delfile *file* : delete file\n");
    printf("wc *file* : count words, sentences, and lines in a file\n");
    printf("exit : exit minishell\n");
    printf("help : show help\n");
}

//delete file
void delfile(char* file) {
    if(!file){
        printf("error: missing file\n");
        return;
    }
    if (remove(file) != 0){
        perror("delfile");
    }
}

//make directory
void makedir(char* dirname) {
    if(!dirname){
        printf("error: missing directory name\n");
        return;
    }
    if(mkdir(dirname, 0755) != 0){
        perror("mkdir");
    }
}

int mywc(char* name) {
    FILE* fp = stdin;
    if(name != NULL){
        fp = fopen(name, "r");
        if(fp == NULL){
            return 0;
        }
    }
    int c = 0, nl = 0, nw = 0, nc = 0, state = OUT;
    while ((c = fgetc(fp)) != EOF){
        ++nc;
        if (c == '\n'){
            ++nl;
        }
        if (c == ' ' || c == '\n' || c == '\t'){
            state = OUT;
        }
        else if (state == OUT){
            state = IN;
            ++nw;
        }
    }

    printf("Lines: %d\nWords: %d\nCharacters: %d\n", nl, nw, nc);
    return 1;
}

int pipeCommandsUnix(char** cmd1, char** cmd2) {
    int pipefd[2];
    pid_t p1, p2;

    //pipe
    if(pipe(pipefd) == -1){
        perror("pipe");
        return -1;
    }

    //child
    p1 = fork();
    if(p1 < 0){
        perror("fork");
        return -1;
    }

    if(p1 == 0){
        //child 1
        close(pipefd[0]);               // close read end
        dup2(pipefd[1], STDOUT_FILENO); // stdout → pipe write
        close(pipefd[1]);

        execvp(cmd1[0], cmd1);
        perror("execvp cmd1");
        exit(1);
    }

    //child
    p2 = fork();
    if(p2 < 0){
        perror("fork");
        return -1;
    }

    if(p2 == 0){
        //child 2
        close(pipefd[1]);
        dup2(pipefd[0], STDIN_FILENO);
        close(pipefd[0]);

        execvp(cmd2[0], cmd2);
        perror("execvp cmd2");
        exit(1);
    }

    // parent
    close(pipefd[0]);
    close(pipefd[1]);

    waitpid(p1, NULL, 0);
    waitpid(p2, NULL, 0);

    return 0;
}

void token(char* str, char** argv) {
    int i = 0;
    char* token = strtok(str, " \n\r");
    while(token){
        argv[i++] = token;
        token = strtok(NULL, " \n\r");
    }
    argv[i] = NULL;
}

//check for pipe command
void checkPipe(char* line) {
    char* left = strtok(line, "|");
    char* right = strtok(NULL, "|");

    if(!left || !right){
        printf("error: missing command\n");
        return;
    }

    char* cmd1[10];
    char* cmd2[10];

    token(left, cmd1);
    token(right, cmd2);
    pipeCommandsUnix(cmd1, cmd2);
}

int main() {
    char path[1024];
    char line[256];
    char* cmd[10];
    while(1){
        getcwd(path, sizeof(path));
        printf("%s> ",path);
        fgets(line, sizeof(line), stdin);

        //check pipe
        if(strchr(line, '|')){
            checkPipe(line);
            continue;
        }

        char* token = strtok(line, " \n\r");
        int i = 0;
        while(token != NULL){
            cmd[i] = token;
            i++;
            token = strtok(NULL, " \n\r");
        }

        cmd[i] = NULL;

        //matching inputs to their commands
        if(strcmp(cmd[0], "exit") == 0){
            break;
        }
        else if(strcmp(cmd[0], "cls") == 0){
            cls();
        }
        else if(strcmp(cmd[0], "help") == 0){
            help();
        }
        else if(strcmp(cmd[0], "cd") == 0){
            cd(cmd[1]);
        }
        else if(strcmp(cmd[0], "cat") == 0){
            cat(cmd[1]);
        }
        else if(strcmp(cmd[0], "copy") == 0){
            copy(cmd[1], cmd[2]);
        }
        else if(strcmp(cmd[0], "echo") == 0){
            echo(cmd);
        }
        else if(strcmp(cmd[0], "wc") == 0){
            mywc(cmd[1]);
        }
        else if(strcmp(cmd[0], "mkdir") == 0){
            makedir(cmd[1]);
        }
        else if(strcmp(cmd[0], "delfile") == 0){
            delfile(cmd[1]);
        }
        else if(strcmp(cmd[0], "dir") == 0){
            listdir(cmd[1] ? cmd[1] : ".", 0);
        }
        else if(strcmp(cmd[0], "exec") == 0){
            exec_cmd(cmd[1], cmd);
        }
    }
}

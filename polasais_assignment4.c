/* 
Author: Isac Polasak
Date: 05/10/2025
Class: CS 374
Assignment 4: Smallsh: A program that functions as a small-shell. It takes commands with inputs and outputs. It allows for printing of the exit statuses,
changing the directory, redirecting input and output, and so on. It also allows for executing non-built-in functions, such as 'ls'. 
Sources: The parser was sourced from the project instructions: https://canvas.oregonstate.edu/courses/1999732/files/110406632?wrap=1
*/

#include <sys/wait.h>
#include <sys/types.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>
#include <string.h>
#include <stdbool.h>


// GLOBAL VARIABLES ===================================================================================================

#define INPUT_LENGTH 2048
#define MAX_ARGS 512
#define MAX_BG_PIDS 100


struct command_line {
    char *argv[MAX_ARGS + 1];     // Contains the user's command line's entry as an array of strings.
    int argc;                     // Contains the number of arguments in the command
    char *input_file;             // Contains the user's input files (if any)
    char *output_file;            // Contains the user's output files (if any)
    bool is_bg;                   // If True, then command should run in background.
};

int last_exit_status = 0;              
int background_running = 0;       // Used to keep track if any background processes are running.
pid_t background_pids[100];       // The IDs of all the Processes running in the background.
bool ignore_BG = false;           // If it's true, then shell will no longer run commands in the background.

struct command_line *parse_input();
void run_command(struct command_line *curr_command);
void print_status(int last_exit_status);
void change_directory(struct command_line *curr_command);
void non_builtin_function(struct command_line *curr_command);
void check_bg_processes(pid_t background_pids[]);
void handle_signals(void);
void SIGTSTP_handler(int signal);
void handle_child_signals(bool is_bg);


// MAIN ===============================================================================================================
int main(){
    // Initialize the background PIDs as null (-1).
    for (int i = 0; i < MAX_BG_PIDS; i++) {  
        background_pids[i] = -1;
    }

    handle_signals();           // Set the signal handlers (such as ignoring SIGINT, or SIGTSTP).

    struct command_line *curr_command;

    while(true){
        curr_command = parse_input();

        // If there's more than one argument and the command doesn't begin with a comment, then run the command.
        if (curr_command->argc != 0 && curr_command->argv[0][0] != '#'){
            run_command(curr_command); 
        }
        if (background_running){
            check_bg_processes(background_pids);
        }
        free(curr_command);
    }
    return EXIT_SUCCESS;
}

// COMMANDLINE PARSER =================================================================================================

struct command_line *parse_input(){
    char input[INPUT_LENGTH];
    struct command_line *curr_command = (struct command_line *) calloc(1, sizeof(struct command_line));
    
    // Get input
    printf(": ");
    fflush(stdout);
    fgets(input, INPUT_LENGTH, stdin);         // Gets the user's input from the terminal and stores it in 'input'.
    // Tokenize the input
    char *token = strtok(input, " \n");        // Start breaking down (tokenizing) 'input' to see user's commands.
    while(token){
        if (!strcmp(token,"<")){               // If there's an input file, it should contain '<'.
            curr_command->input_file = strdup(strtok(NULL," \n"));
        } else if(!strcmp(token,">")){         // If there's an output file, it should contain '>'.
            curr_command->output_file = strdup(strtok(NULL," \n"));
        } else if(!strcmp(token,"&")){         // If the user's command contains '&' then the command should run in BackGround.
            if (!ignore_BG){                   // If it's not ignoring background mode (it's not in foreground only mode)...
                curr_command->is_bg = true;    // then allow is_bg to be true, otherwise don't allow it to be true.
            } else {
                curr_command->is_bg = false;
            }
        } else{                                // If there's no <, >, or & it handles it normally otherwise.
            curr_command->argv[curr_command->argc++] = strdup(token); 
            }
        token = strtok(NULL," \n");
    }
    return curr_command;
}

// RUN COMMAND ========================================================================================================

void run_command(struct command_line *curr_command){
    if (strcmp(curr_command->argv[0], "exit") == 0){
        for (int i = 0; i < MAX_BG_PIDS; i++) {    // If it's exiting, then kill all background commands.
            if (background_pids[i] != -1) {
                kill(background_pids[i], SIGTERM);
            }
        }
        free(curr_command);
        exit(EXIT_SUCCESS);
    } else if (strcmp(curr_command->argv[0], "status") == 0){
        print_status(last_exit_status);
        return;
    }
    else if (strcmp(curr_command->argv[0], "cd") == 0){
        change_directory(curr_command);
        return;
    }
    else {
        non_builtin_function(curr_command);
        return;
    }
}

// CHANGE DIRECTORY ====================================================================================================

void change_directory(struct command_line *curr_command){
    char *homeDirectory = getenv("HOME");  // First get the value for HOME in the environment.
    char *newPath = homeDirectory;         // Then set it as the new directory.
    if (curr_command->argc != 1){          // And if there's an actual pathway the user inputted, then set that one as the new path.
        newPath = curr_command->argv[1];
    }
    if (chdir(newPath) == -1) {            // And finally change the directory to that path. If it doesn't exist it will print an error.
        printf("%s: no such file or directory\n", newPath);
        fflush(stdout);
    }
}

// PRINT STATUS ======================================================================================================

void print_status(int last_exit_status){
    if (WIFEXITED(last_exit_status)) {           // so check the status if exited on its own or by signal.
        printf("exit value %d\n", last_exit_status);
        fflush(stdout);
        return;
    } else if (WIFSIGNALED(last_exit_status)) {
        printf("terminated by signal %d\n", WTERMSIG(last_exit_status));
        fflush(stdout);
    }
}

// Non Built In Functions ============================================================================================

void non_builtin_function(struct command_line *curr_command){
    pid_t child_PID = fork();
    int exec_status;
    
// PARENT ----------------------------------------------------------------------------------------------------------------------
    if (child_PID > 0){                 // If it's the parent...

        if (!curr_command->is_bg){      // If the command is not in the background (it's in the foreground), wait for child.
            int wait_status;            // wait_status will contain the exit status of the child process, i.e., if/how child terminated. 
            pid_t exit_status = waitpid(child_PID, &wait_status, 0);  // exit_status will contain PID of child waited for if successful.

            if (WIFEXITED(wait_status)) {
                last_exit_status = WEXITSTATUS(wait_status);   // Child exited normally, set  to exit status
            } else if (WIFSIGNALED(wait_status)) {
                last_exit_status = WTERMSIG(wait_status);      //  terminated by signal, set last_exit_status to signal number
                printf("terminated by signal %d\n", last_exit_status);
                fflush(stdout);
            }
            return;
        
        } else if (curr_command->is_bg){                  // If it's a background command, don't wait for the child.

            background_running = 1;                       // BG running flag set to 1, to know to loop through list.
            printf("background pid is %d\n", child_PID);  // Print the background command's PID.
            fflush(stdout);
            for (int i = 0; i < MAX_BG_PIDS; i++){        // Iterate over list of bg processes
                if (background_pids[i] == -1){            // if there's a null one, insert the child PID there.
                    background_pids[i] = child_PID;
                    break;
                }
            }
            if (background_running){
                check_bg_processes(background_pids);
            }   
            return;
        }

// CHILD ----------------------------------------------------------------------------------------------------------------------
    } else if (child_PID == 0){                           // If it's the child, then use the exec function

    // Here redirect the input and outputs:
        if (curr_command->input_file != NULL){
        // dup2 will put the current input location to the output file. (Instead of printing to stdout for e.g., it will print in the output file).
            int fd_read = open(curr_command->input_file, O_RDONLY);  // Open the input file as read only
            if (fd_read == -1){
                printf("cannot open %s for input\n", curr_command->input_file);
                fflush(stdout);
                exit(1);
            }
            int result = dup2(fd_read, 0);      // Redirect the stdin to the input file and then close it.
            close(fd_read);
            if (result == -1) {                 // If redirection resulted in error, print the error and set status to 1.
                perror("dup2");
                exit(1);
            }
        }
        if (curr_command->output_file != NULL){
        // Repeat the same thing but for writing to output file rather than reading from input files.
            int fd_write = open(curr_command->output_file, O_WRONLY | O_CREAT | O_TRUNC, 0644); // Open the input file as write only
            if (fd_write == -1){
                printf("cannot open %s for output\n", curr_command->output_file);
                fflush(stdout);
                exit(1);
            }
            int result = dup2(fd_write, 1);     // Redirect the stdout to the output file and then close it.
            close(fd_write);
            if (result == -1) {                 // If redirection resulted in error, print the error and set status to 1.
                perror("dup2");
                exit(1);
            }
        }

        if (curr_command->is_bg){   
            handle_child_signals(true);
            if (curr_command->output_file == NULL){
                int fd_out = open("/dev/null", O_WRONLY);
                dup2(fd_out, 1);
                close(fd_out);
            }
            if (curr_command->input_file == NULL){
                int fd_in = open("/dev/null", O_RDONLY);
                dup2(fd_in, 0);
                close(fd_in);
            }
        } else {
            handle_child_signals(false);
        }

        exec_status = execvp(curr_command->argv[0], curr_command->argv); // And now feed it into the exec function.
        printf("%s: no such file or directory\n", curr_command->argv[0]); // If exec doesn't work, it will exit with exit failure.
        fflush(stdout);
        exit(EXIT_FAILURE);
    }
}

// Check Background Processes Progress ========================================================================================

void check_bg_processes(pid_t background_pids[]){
    for (int i = 0; i < MAX_BG_PIDS; i++){         // Iterate over list of PIDs in background.
        if (background_pids[i] > 0) {              // If the PID is valid (not null (-1)), then check if it's done.
            int status;                            // Will save exit status here
            
            // Returns the PID in result if completed, otherwise 0 if still running or -1 if failed.
            pid_t result = waitpid(background_pids[i], &status, WNOHANG);  

            if (result == background_pids[i]) {    // if the result == the current pid, then that process is completed.
                if (WIFEXITED(status)) {           // so check the status if exited on its own or by signal.
                    printf("background pid %d is done: exit value %d\n", result, WEXITSTATUS(status));
                    fflush(stdout);
                } else if (WIFSIGNALED(status)) {
                    printf("background pid %d is done: terminated by signal %d\n", result, WTERMSIG(status));
                    fflush(stdout);
                }
                background_pids[i] = -1;           // Once you print the status, set the current pid to null (-1).
            }
        }
    }
}

// Handle SIGINT and SIGTSTP signals ========================================================================================

void handle_signals(void){
    
    // SIGTSTP - If parent receives signal, changes to foreground only, or to foreground and background.
        struct sigaction SIGTSTP_action = {0};       // Set the SIGTSTP struct...
        SIGTSTP_action.sa_handler = SIGTSTP_handler; // Make the handler the toggle between BG and FG. 
        sigfillset(&SIGTSTP_action.sa_mask);         // block all other symbols while handling.
        SIGTSTP_action.sa_flags = SA_RESTART;
        sigaction(SIGTSTP, &SIGTSTP_action, NULL);   // and if the signal = SIGTSTP, then it should call the handler.

    // SIGINT – Parent always ignores SIGINT
        struct sigaction SIGINT_action = {0};        // Set the SIGINT_action struct to ignore SIGINT.
        SIGINT_action.sa_handler = SIG_IGN;      
        sigaction(SIGINT, &SIGINT_action, NULL);  
}

// Handle child's SIGINT and SIGTSTP signals ========================================================================================

void handle_child_signals(bool is_bg){
    // SIGTSTP - Children ignore TSTP signals.
        struct sigaction SIGTSTP_child = {0};
        SIGTSTP_child.sa_handler = SIG_IGN; 
        sigaction(SIGTSTP, &SIGTSTP_child, NULL); 

    // SIGINT –  If it's foreground, run SIGINT, if it's background ignore SIGINT.
        struct sigaction SIGINT_child = {0};
        if (is_bg){
            SIGINT_child.sa_handler = SIG_IGN;           
            sigaction(SIGINT, &SIGINT_child, NULL);     
        } else { 
            SIGINT_child.sa_handler = SIG_DFL; 
            sigaction(SIGINT, &SIGINT_child, NULL);      
        }
}

// Handle parent's SIGTSTP signal; changes to fg mode only, or to fg and bg ============================================================

void SIGTSTP_handler(int signal){
    char* message;
    if (!ignore_BG){
        ignore_BG = true;
        message = "Entering foreground-only mode (& is now ignored)\n";
    } else {
        ignore_BG = false;
        message = "Exiting foreground-only mode\n";
    }
    write(STDOUT_FILENO, message, strlen(message));
    fflush(stdout);
}
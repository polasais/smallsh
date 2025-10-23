# Smallsh - A Custom Shell Implementation

A simple Unix shell implementation written in C that provides basic command-line functionality including process management, I/O redirection, and signal handling.

## Author
Isac Polasak  
CS 374 - Operating Systems  
Date: 05/10/2025

## Description

Smallsh is a custom shell program that mimics basic functionality of standard Unix shells. It supports command execution, background processes, I/O redirection, and includes three built-in commands.

## Features

### Built-in Commands
- **exit**: Terminates the shell and kills all background processes
- **cd**: Changes the current working directory
  - `cd` - Changes to HOME directory
  - `cd [path]` - Changes to specified path
- **status**: Displays the exit status or terminating signal of the last foreground process

### Core Functionality
- Execute non-built-in commands (e.g., `ls`, `cat`, `grep`)
- Background process execution using `&`
- Input redirection using `<`
- Output redirection using `>`
- Comment lines starting with `#` are ignored
- Automatic checking and reporting of completed background processes

### Signal Handling
- **SIGINT (Ctrl-C)**: 
  - Parent shell ignores this signal
  - Foreground child processes terminate normally
  - Background child processes ignore this signal
  
- **SIGTSTP (Ctrl-Z)**:
  - Toggles between foreground-only mode and normal mode
  - In foreground-only mode, the `&` operator is ignored
  - Displays status messages when toggling modes

## Technical Specifications

- Maximum command line length: 2048 characters
- Maximum arguments per command: 512
- Maximum concurrent background processes: 100

## Usage Examples

```bash
# Basic command execution
: ls -la

# Change directory
: cd /home/user/documents
: cd

# Run command in background
: sleep 10 &
background pid is 12345

# Input/output redirection
: wc < input.txt > output.txt

# Check last exit status
: status
exit value 0

# Run command with redirection in background
: sort < unsorted.txt > sorted.txt &

# Exit the shell
: exit
```

## Compilation

```bash
gcc -std=c99 -o smallsh polasais_assignment4.c
```

## Running

```bash
./smallsh
```

## Implementation Details

### Process Management
- Uses `fork()` to create child processes
- Parent waits for foreground processes using `waitpid()`
- Background processes are tracked in an array and checked periodically
- All background processes are terminated when shell exits

### I/O Redirection
- Input redirection opens files in read-only mode
- Output redirection creates/truncates files with 0644 permissions
- Background processes without explicit redirection use `/dev/null`

### Signal Handling
- Custom signal handlers for SIGINT and SIGTSTP
- Children inherit modified signal dispositions based on execution mode
- Foreground-only mode toggles via SIGTSTP handler

## Known Limitations

- Does not support pipes (`|`)
- Does not expand environment variables (except HOME for `cd`)
- Does not support command history
- Limited to 100 concurrent background processes
- No job control (cannot bring background processes to foreground)

## Sources

Parser implementation sourced from course materials:  
https://canvas.oregonstate.edu/courses/1999732/files/110406632

## License

Educational project for CS 374 coursework.
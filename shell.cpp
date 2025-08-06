// POSIX Headers
#include <fcntl.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

// C++ STL
#include <algorithm>
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>
using namespace std;

// Custom Exit status for deubgging
enum ExitStatus {
  SUCCESS = 0,
  SYNTAX_ERROR = 100,
  REDIRECTION_ERROR = 101,
  FILE_NOT_EXIST = 102,
  FILE_NOT_SPECIFIED = 103,
  EXPECTED_TOKEN = 104,
  CH_DIR = 105,
  NOT_SAFE = 106,
  NO_JOB_CONTROL = 107,
  INVALID_ARGUMENT = 108,
  STOPPED = 109,
  COMMAND_NOT_FOUND = 127
};

struct Job;
// Global variables Declarations, used through out the program
char **args; // contain tokens from user inputs - an array of c-style strings
vector<Job>
    jobs; // contains different foreground/background jobs along with some info
bool safe_mode =
    false; // Flag to indicate whether commands should run in safe mode
const char *dang_cmds[] = {
    "rm",     "mv",    "kill",  "shutdown", // Commands to block in safe mode
    "reboot", "chown", "chmod", NULL};

// Job Structure
typedef struct Job {
  int pid, gid;
  string state;
  char *cmd[50];
  Job() { // Constructor
    pid = gid = -1;
    for (int i = 0; i < 50; i++) {
      cmd[i] = NULL; // NULL-initialise the pointers
    }
  }
  // assignment overloading
  Job &operator=(char **args) {
    int i = 0;
    while (args[i] != NULL) {
      cmd[i] =
          new char[100]; // Allocate new memory to store the string, (Deep copy)
      strcpy(cmd[i], args[i]);
      i++;
    }
    cmd[i] = NULL; // NULL terminate the array
    return *this;  // return the refernce of the current object
  }

  // Copy constructor
  Job(const Job &other) { // Custom deep copy constructor to prevent memory
                          // crashes (like double free)
    pid = other.pid;
    gid = other.gid;
    state = other.state;
    for (int i = 0; i < 50; i++) {
      if (other.cmd[i]) {       // copy if cmd[i] is not NULL
        cmd[i] = new char[100]; // allocate new memory
        strcpy(cmd[i], other.cmd[i]);
      } else {
        cmd[i] = NULL;
      }
    }
  }
  // Copy assignment operator
  Job &operator=(const Job &other) {
    if (this == &other)
      return *this;

    // Free existing memory to prevent memory crashes
    for (int i = 0; i < 50; i++) {
      delete[] cmd[i];
      cmd[i] = NULL;
    }

    // Copy from other
    pid = other.pid;
    gid = other.gid;
    state = other.state;
    for (int i = 0; i < 50; i++) {
      if (other.cmd[i]) {
        cmd[i] = new char[100];
        strcpy(cmd[i], other.cmd[i]);
      }
    }

    return *this;
  }
  ~Job() { // Destructor
    int i = 0;
    while (cmd[i] != NULL) {
      delete[] cmd[i];
      i++;
    }
  }
} Job;

// Function to check if the commands are safe to execute in Safe Mode
bool safe_to_execute(char **arr) {
  for (int i = 0; dang_cmds[i] != NULL; i++) {
    if (strcmp(dang_cmds[i], arr[0]) == 0)
      return false;
  }
  return true;
}

// Function to display the Shell usage stats of user
void shell_stats() {
  int total_commands = 0;
  int total_sessions = 0;
  int background_jobs = 0;
  int forground_jobs = 0;
  int safe_mode_commands = 0;
  int successful_commands = 0;
  int failed_commands = 0;
  ifstream logfile(
      "log.txt"); // Open log.txt file to read the logs
  string line;
  while (getline(logfile, line)) { // Loop runs untill there's no line to read
    if (line.find("Session Started") != string::npos)
      total_sessions++;
    if (line.find("Session Started") == string::npos and
        line.find("- PID:") == string::npos)
      total_commands++;
    if (line.find("&") != string::npos and
        line.find("Exit Status:") == string::npos)
      background_jobs++;
    if (line.find("&") == string::npos and line.find("PID") == string::npos and
        line.find("cd") == string::npos and line.find("bg") == string::npos and
        line.find("fg") == string::npos and
        line.find("stats") == string::npos and
        line.find("clear") == string::npos and
        line.find("- Session Started") == string::npos and
        line.find("safe mode on") == string::npos and
        line.find("safe mode off") == string::npos)
      forground_jobs++;
    if (line.find("Ran in Safe Mode") != string::npos &&
        line.find("Ran in Safe Mode") + 16 == line.length())
      safe_mode_commands++;
    if (line.find("Exit Status: 0") != string::npos and
        line.find("PID:") == string::npos)
      successful_commands++;
    if (line.find("Session Started") == string::npos and
        line.find("- PID:") == string::npos and
        line.find("Exit Status:") != string::npos and
        line.find("Exit Status: 0") == string::npos)
      failed_commands++;
  }

  // print the usage stats
  cout << "===== Shell Usage Stats =====" << endl;
  cout << "🟢 Total commands run: " << total_commands << endl;
  cout << "🔁 Sessions started: " << total_sessions << endl;
  cout << "🛡️  Commands in Safe Mode: " << safe_mode_commands << endl;
  cout << "✅ Successful commands: " << successful_commands << endl;
  cout << "❌ Failed commands: " << failed_commands << endl;
  cout << "🔄 Background jobs: " << background_jobs << endl;
  cout << "🎯 Forground jobs: " << forground_jobs << endl;
}

// Function to log the user commands in the log file
void log_command(char *cmd, bool timestamp, bool safe_mode, int exitcode = -1) {
  char *timestr = nullptr;
  ofstream logfile("log.txt",
                   ios::app); // Open output file stream for log.txt
  if (timestamp) {
    time_t currtime = time(nullptr); // raw time in seconds format since epoch
    timestr = ctime(&currtime);      // formatted string representation of time
    timestr[strlen(timestr) - 1] =
        '\0'; // remove the newline character at the end
  }
  if (timestamp)
    logfile << "[" << timestr << "]" << " - " << cmd;
  else
    logfile << cmd;
  if (exitcode != -1)
    logfile << " | Exit Status: " << exitcode;
  if (safe_mode)
    logfile << " | Ran in Safe Mode\n";
  else
    logfile << "\n";
  logfile.close();
}

// Debug function to print the arguments list/array of c-style strings
void printargs(char **args) {
  int i = 0;
  while (args[i] != NULL and strcmp(args[i], "") != 0) {
    cout << args[i++] << " ";
  }
}

// Custom tokeniser to separate tokens on different delimiters
char **tokenise(
    char *buffer) { // Returns separated tokens in an array of c-style strings
  char **args = new char *[50](); // Allocate memory for array
  int i = 0;
  int j = 0;
  while (buffer[i] !=
         '\0') { // The loop runs untill a null character is encountered
    char *token = new char[50]; // Allocate memory for token/c-style string
    int k = 0;
    // Quotes Parsing
    if (buffer[i] == '\'' or buffer[i] == '"') {
      char quote = buffer[i++]; // Store the type of Quote
      token[k++] = quote;
      while (buffer[i] and
             buffer[i] != quote) { // Runs untill the same quote appears again
        token[k++] = buffer[i++];
      }
      if (buffer[i] == '\0') {
        // multi line parsing not implemented yet
      } else {
        token[k++] = buffer[i++];
        token[k] = '\0'; // Token contains the whole string enclosed in Quotes
        if (strcmp(token, "''") == 0) {
          strcpy(token, "");
        }
        args[j++] = token;
        continue;
      }
    }

    while (buffer[i] != '\0' and buffer[i] != '<' and buffer[i] != '>' and
           buffer[i] != ' ' and buffer[i] != '&' and buffer[i] != '%' and
           buffer[i] != '|') {
      token[k++] = buffer[i++]; // Add the characters to the token
    }
    token[k] = '\0'; // NuLL terminate the token/c-style string
    if (token[0] != '\0') {
      args[j++] = token;
    } else {
      if (buffer[i] == ' ')
        i++; // skip the white space
      else if (buffer[i] == '<' or buffer[i] == '>' or buffer[i] == '&' or
               buffer[i] == '%' or buffer[i] == '|') {
        token[k++] = buffer[i++];
        if (buffer[i] != '\0' and buffer[i] == buffer[i - 1])
          token[k++] = buffer[i++];
        token[k] = '\0';
        args[j++] = token;
      }
    }
  }
  args[j] = NULL; // NUll terminate the array
  return args;
}

// Function to strip quotes from the arguments/string
void stripquotes(char *str) {
  int len = strlen(str);
  if (len >= 2 && ((str[0] == '\'' && str[len - 1] == '\'') or
                   (str[0] == '"' && str[len - 1] == '"'))) {
    // Shift left to remove the first quote
    for (int i = 1; i < len - 1; i++) {
      str[i - 1] = str[i];
    }
    str[len - 2] = '\0'; // Remove last quote
  }
}

// Function overloading for array of c-style strings
void stripquotes(char **arr) {
  int i = 0;
  while (arr[i] != NULL) {
    stripquotes(arr[i++]);
  }
}

// Function to take the input from user using heredoc operator
int heredoc(char **args) {
  int i = 0;
  char delimiter[50]; // Delimiter for indicating the end of input
  int rdfd = -1;      // File Descriptor for the FIFO, intially set to -1
  int count = 0;
  while (args[i] != NULL) {
    if (strcmp(args[i++], "<<") == 0) {
      strcpy(delimiter, args[i]);
      stripquotes(delimiter); // strip the quotes if present
      unlink("heredoc1");     // Remove the FIFO to avoid leftover data or name
                              // conflicts
      mkfifo("heredoc1", 0777);                       // Create a FIFO
      rdfd = open("heredoc1", O_RDONLY | O_NONBLOCK); // For the reader
      int fd = open("heredoc1", O_WRONLY);            // For the writer
      while (
          1) { // Runs untill the user enters delimiter to mark the end of input
        char *buffer = new char[1000];
        memset(buffer, 0, 1000); // Initialize the buffer with null bytes
        write(STDOUT_FILENO, "> ", 2);
        int n = read(STDIN_FILENO, buffer, 1000);
        buffer[n - 1] = '\0';
        if (strcmp(buffer, delimiter) == 0)
          break;
        buffer[n - 1] = '\n';
        write(fd, buffer, n); // Send the buffer contents to the FIFO
        delete[] buffer;
      }
      close(fd); // Close the writer
    }
  }
  return rdfd; // Return the read end of the FIFO without closing it
}

// Function to perform the I/O redirection for the commands
void inout_redirection(char **args) {
  int i = 0;
  while (args[i] != NULL and strcmp(args[i], "|") != 0) {
    if (strcmp(args[i], ">") == 0) {
      // redirect the output
      char file[50];
      strcpy(file, args[i + 1]);
      stripquotes(file);
      int fd = open(file, O_WRONLY | O_CREAT | O_TRUNC, 0777);
      dup2(fd, STDOUT_FILENO); // Duplicate `fd` to stdout so output goes to
                               // file instead of terminal
      close(fd);
    } else if (strcmp(args[i], ">>") == 0) {
      // redirect the output
      char file[50];
      strcpy(file, args[i + 1]);
      stripquotes(file);
      int fd = open(file, O_WRONLY | O_CREAT | O_APPEND, 0777);
      dup2(fd, STDOUT_FILENO);
      close(fd);
    }

    else if (strcmp(args[i], "<") == 0) {
      // redirect the input
      char file[50];
      strcpy(file, args[i + 1]);
      stripquotes(file);
      int fd = open(file, O_RDONLY, 0777);
      if (fd > 2)
        dup2(fd, STDIN_FILENO);
      else
        exit(FILE_NOT_EXIST);
      close(fd);
    }
    i++;
  }
}

// Parse and return the command arguments starting from index `i`,
// skipping operators and  associated filenames
char **fetch_command(int i, int *next_idx) {
  char **newargs = new char *[50]();
  int j = 0;
  while (args[i] != NULL) {
    if (strcmp(args[i], "&") == 0)
      break;
    if (strcmp(args[i], "|") == 0) {
      if (next_idx)
        *next_idx = i + 1;
      break;
    }
    const char *arr[] = {"<", "<<", ">", ">>"};
    int k = 0;
    for (k = 0; k <= 3; k++) {
      if (args[i] and strcmp(args[i], arr[k]) == 0) {
        i += 2; // skip the filename associated with redirection operator
        break;
      }
    }

    if (k >= 4) {
      newargs[j] = new char[100];
      strcpy(newargs[j++], args[i++]);
    }
  }
  newargs[j] =
      NULL; // Null-terminate the argument array for exec-style functions
  return newargs;
}

// Function to check syntax error in user typed command
int check_errors(char *args[]) {
  int i = 0;
  while (args[i] != NULL) {
    const char *arr[] = {">>", ">", "<<", "<"};
    if (strcmp(args[0], "&") == 0 or
        (strcmp(args[i], "&") == 0 and args[i + 1] != NULL))
      return (SYNTAX_ERROR);
    bool flag1 = false, flag2 = false;
    for (int j = 0; j <= 3; j++) {
      if (strcmp(args[i], arr[j]) == 0)
        flag1 = true;
      if (args[i + 1] and strcmp(args[i + 1], arr[j]) == 0)
        flag2 = true;
    }
    if (flag1 and flag2)
      return (REDIRECTION_ERROR);

    if ((strcmp(args[i], ">") == 0 or strcmp(args[i], ">>") == 0 or
         strcmp(args[i], "<") == 0) and
        (args[i + 1] == NULL or
         (args[i + 1] != NULL and strcmp(args[i + 1], "''") == 0)))
      return (FILE_NOT_SPECIFIED);
    else if (args[i + 1] != NULL &&
             (strcmp(args[i], ">") == 0 || strcmp(args[i], ">>") == 0 ||
              strcmp(args[i], "<") == 0 || strcmp(args[i], "<<") == 0) &&
             (strcmp(args[i + 1], "&") == 0 || strcmp(args[i + 1], "|") == 0 ||
              strcmp(args[i + 1], "&&") == 0 || strcmp(args[i + 1], "||") == 0))
      return (SYNTAX_ERROR);

    else if (strcmp(args[i], "<<") == 0 and args[i + 1] == NULL)
      return (EXPECTED_TOKEN);
    i++;
  }
  return (SUCCESS);
}

// Function to print the command in Job Object
void print_job_command(int id) {
  for (int i = 0; i < jobs.size(); i++) {
    if (jobs[i].pid == id) {
      int j = 0;
      while (jobs[i].cmd[j] != NULL) {
        cout << jobs[i].cmd[j++] << " ";
      }
    }
  }
}

void print_errors(int codes) {
  switch (codes) {
  case SYNTAX_ERROR:
    cout << "Syntax Errror\n";
    break;
  case REDIRECTION_ERROR:
    cout << "Invalid Redirection Symbol\n";
    break;
  case FILE_NOT_EXIST:
    cout << "No such file or directory\n";
    break;
  case FILE_NOT_SPECIFIED:
    cout << "Expected 'Filename\n";
    break;
  case EXPECTED_TOKEN:
    cout << "Expected 'Token\n";
    break;
  case COMMAND_NOT_FOUND:
    cout << "Command not found\n";
    break;
  case NOT_SAFE:
    cout << "Command blocked for safety. Disable safe mode to execute.\n";
    break;
  }
}

// Function to check whether the command is backgrounded
bool check_bg_execution() {
  int i = 0;
  while (args[i] != NULL)
    i++;
  return (strcmp(args[i - 1], "&") == 0);
}

// Function to check if heredoc operator appears after input redirection
bool isheredoclater(char **args) {
  char *op;
  int i = 0;
  while (args[i] != NULL) {
    if (strcmp(args[i], "<<") == 0 or strcmp(args[i], "<") == 0)
      op = args[i];
    i++;
  }
  return (strcmp(op, "<<") == 0);
}

void remove_jobs(int id) {
  for (int i = 0; i < jobs.size(); i++) {
    if (jobs[i].pid == id) {
      jobs.erase(jobs.begin() + i);
      break;
    }
  }
}
// Function to change the state of the job
void state_change(int pid, const char *state) {
  for (int i = 0; i < jobs.size(); i++) {
    if (jobs[i].pid == pid) {
      jobs[i].state = state;
      return;
    }
  }
  // if pid not found, create the Job object
  Job job;
  job.pid = job.gid = pid;
  job.state = state;
  job = args;
  jobs.push_back(job);
}

// Signal Handler for handling "SIGCHLD"
void handler(int no, siginfo_t *info, void *context) {
  unlink("heredoc1"); // Remove the FIFO after the job is finished
  int status;
  int id;
  while ((id = waitpid(-1, &status, WUNTRACED | WNOHANG)) >
         0) { // Loop stops if no child exited or stopped
    if (WIFEXITED(status)) {
      cout << "BG: " << "[" << id << "]"
           << " - Exit Status: " << WEXITSTATUS(status) << "\t";
      print_job_command(id);
      cout << endl;
      print_errors(WEXITSTATUS(status));
      // log command
      char cmd[100];
      snprintf(cmd, sizeof(cmd), "PID: %d", id);
      log_command(cmd, true, safe_mode, WEXITSTATUS(status));
    } else if (WIFSIGNALED(status)) {
      cout << "BG: " << "[" << id << "]" << " - Killed\t";
      print_job_command(id);
      cout << endl;
      // log command
      char cmd[100];
      snprintf(cmd, sizeof(cmd), "PID: %d", id);
      log_command(cmd, true, safe_mode, 128 + WTERMSIG(status));
    } else if (WIFSTOPPED(status)) {
      for (int i = 0; i < jobs.size(); i++) {
        if (jobs[i].pid == id) {
          jobs[i].state = "Stopped"; // Change the state to "Stopped"
          break;
        }
      }
      // log command
      char cmd[100];
      snprintf(cmd, sizeof(cmd), "PID: %d", id);
      log_command(cmd, true, safe_mode, 128 + WSTOPSIG(status));
      continue;
    }
    remove_jobs(id); // Remove the job from the list if it exited or is killed
  }
}

void deallocate_memory(char **arr) {
  for (int i = 0; i < 50; i++) {
    if (arr[i] != NULL)
      delete[] arr[i];
  }
  delete[] arr;
}

void printjobs() {
  if(jobs.size()==0) {
    cout<<"No jobs exits";
    return;
  }
  cout << "size of job: " << jobs.size() << endl;
  cout << "PID\tGID\tState" << endl;
  for (int i = 0; i < jobs.size(); i++) {
    cout << jobs[i].pid << "\t" << jobs[i].gid << "\t" << jobs[i].state;
    if(i!=jobs.size()-1) cout<<endl;
  }
}

// Functions for managing Pipe execution

int count_pipes() { // Function to count the number of pipes
  int i = 0, count = 0;
  while (args[i] != NULL) {
    if (strcmp(args[i++], "|") == 0) {
      count++;
    }
  }
  return count;
}

// Function to fork child process for each command chained using pipes
void pipe_execution() {
  int count = count_pipes();
  int pipes[count][2]; // Array to store all the pipes
  // create the pipes
  for (int i = 0; i < count; i++) {
    if (pipe(pipes[i]) == -1) {
      exit(1);
    }
  }

  int start = 0;
  // Fork child for each command
  for (int i = 0; i <= count; i++) {
    char *childargs[100];
    int index = 0;
    for (int k = start; args[k] != NULL and strcmp(args[k], "|") != 0; k++) {
      childargs[index++] = args[k]; // Store only the current command's
                                    // arguments for the child process
    }
    childargs[index] = NULL;
    int next = 0;
    char **executable = fetch_command(
        start,
        &next);   // Store only program's arguments for exec-style functions
    start = next; // Update the start index to point to the next command
    int heredocfd = heredoc(childargs); // Handle the heredoc operator and
                                        // return the read-end file descriptor
    int id = fork();
    if (id == 0) {
      // command/child process

      // close other pipes ends
      for (int j = 0; j < count; j++) {
        if (j == i or j == i - 1)
          continue; // skip closing the pipes needed for the current command
        else {
          close(pipes[j][0]);
          close(pipes[j][1]);
        }
      }
      int fd = dup(STDOUT_FILENO);
      // input redirection to pipe
      if (i > 0) { // this block skips the first child
        dup2(pipes[i - 1][0], STDIN_FILENO);
        close(pipes[i - 1][0]); // close the read annd write end of the pipe
        close(pipes[i - 1][1]);
      }
      // I/O redirection for operators <<, <, >, >>
      inout_redirection(childargs);
      if (heredocfd != -1 and isheredoclater(childargs)) {
        dup2(heredocfd, STDIN_FILENO);
        close(heredocfd);
      }

      // Output redirection to pipe
      if (i != count) { // Skips the last command
        dup2(pipes[i][1], STDOUT_FILENO);
        close(pipes[i][0]); // Close the read and write ends
        close(pipes[i][1]);
      }
      deallocate_memory(args);
      stripquotes(executable);
      if (executable[0]) {
        if (!safe_mode or safe_to_execute(executable)) {
          execvp(executable[0], executable);
          printargs(executable);
          deallocate_memory(executable);
          cout << ": Command not found\n";
          exit(COMMAND_NOT_FOUND);

        } else
          exit(NOT_SAFE);
      } else {
        deallocate_memory(executable);
        exit(SUCCESS);
      }
    } else {
      // parent process
      deallocate_memory(executable);
      continue;
    }
  }
  // Close all the pipes in parent process
  for (int i = 0; i < count; i++) {
    close(pipes[i][0]);
    close(pipes[i][1]);
  }

  int st;
  while (waitpid(-1, &st, WUNTRACED) > 0) { // Reap all the children
    if (WIFEXITED(st)) {
      if (WEXITSTATUS(st) != COMMAND_NOT_FOUND)
        print_errors(WEXITSTATUS(st));
    }
  }
}

// Function to take user input
int user_input(char buffer[100]) {
  char path[100];
  getcwd(path, 100);
  if (safe_mode)
    cout << path << " -- SAFE MODE -- > " << flush;
  else
    cout << path << " > " << flush;
  memset(buffer, 0, 100);
  int n = read(0, buffer, 100);
  return n;
}

void handle_cd_command(char **newargs, char *buffer) {
  if (newargs[2] != NULL) {
    cout << "cd: too many arguments.." << endl;
    deallocate_memory(newargs);
    deallocate_memory(args);
    // log command
    log_command(buffer, true, safe_mode, INVALID_ARGUMENT);
    return;
  } else if (newargs[1] != NULL) {
    if (chdir(newargs[1]) == 0) { // Change the directory
      log_command(buffer, true, safe_mode, 0);
    } else {
      cout << "cd: Directory not found !\n";
      log_command(buffer, true, safe_mode, 1);
    }
    deallocate_memory(newargs);
    deallocate_memory(args);
    return;
  }
  deallocate_memory(newargs);
  deallocate_memory(args);
  // log command
  log_command(buffer, true, safe_mode, 0);
}

void handle_stats_command(char **newargs, char *buffer) {
  if (newargs[1] != NULL) {
    cout << "stats: too many arguments\n";
    deallocate_memory(newargs);
    deallocate_memory(args);
    // log command
    log_command(buffer, true, safe_mode, INVALID_ARGUMENT);
    return;
  }
  shell_stats(); // Print the stats
  deallocate_memory(newargs);
  deallocate_memory(args);
  // log command
  log_command(buffer, true, safe_mode, 0);
}

void handle_safemode_command(char **newargs, char *buffer) {
  if (newargs[1] and strcmp(newargs[1], "mode") == 0) {
    if (newargs[2] and
        (strcmp(newargs[2], "on") == 0 or strcmp(newargs[2], "off") == 0)) {
      safe_mode = strcmp(newargs[2], "on") == 0 ? true : false;
      deallocate_memory(newargs);
      deallocate_memory(args);
      // log command
      log_command(buffer, true, safe_mode, 0);
      return;
    } else {
      cout << "no such command , did you mean safe mode on/off ?\n";
      deallocate_memory(newargs);
      deallocate_memory(args);
      // log command
      log_command(buffer, true, safe_mode, COMMAND_NOT_FOUND);
      return;
    }
  }
  cout << "no such command , did you mean safe mode on/off ?\n";
  deallocate_memory(newargs);
  deallocate_memory(args);
  // log command
  log_command(buffer, true, safe_mode, COMMAND_NOT_FOUND);
}

// Function to wait for child process and reap it
void wait_for_child(char *buffer, int id, pid_t shell_pgid) {
  int status;
  int wid = waitpid(id, &status, WUNTRACED);
  tcsetpgrp(STDIN_FILENO, shell_pgid);
  unlink("heredoc1");
  if (wid > 0 and WIFEXITED(status)) {
    int code = WEXITSTATUS(status);
    cout << "\nExit Status: " << code << endl;
    remove_jobs(id);
    print_errors(code);
    // log command
    log_command(buffer, true, safe_mode, code);
  } else if (wid > 0 and WIFSTOPPED(status)) {
    cout << "\n[" << wid << "]" << " - Stopped by Signal: " << WSTOPSIG(status)
         << endl;
    state_change(id, "Stopped");
    // log command
    log_command(buffer, true, safe_mode, 128 + WSTOPSIG(status));
  } else if (wid > 0 and WIFSIGNALED(status)) {
    cout << "\n[" << wid << "]" << " - Killed by Signal: " << WTERMSIG(status)
         << endl;
    remove_jobs(id);
    // log command
    log_command(buffer, true, safe_mode, 128 + WTERMSIG(status));
  }
}

/* new version of fg command handle*/
void handle_fg_command(char **newargs, char *buffer, pid_t shell_pgid) {
  if (check_bg_execution()) {
    cout << "No job control\n";
    // log command
    log_command(buffer, true, safe_mode, NO_JOB_CONTROL);
    deallocate_memory(newargs);
    deallocate_memory(args);
    return;
  }
  if (newargs[1] and strcmp(newargs[1], "%") == 0 and newargs[2] and
      newargs[3] == NULL) {
    size_t size;
    int process_to_continue;
    try {
      process_to_continue =
          stoi(newargs[2], &size); // Convert String to Integer
    } catch (const exception &e) {
      cout << "Invalid argument" << endl;
      // log command
      log_command(buffer, true, safe_mode, INVALID_ARGUMENT);
      deallocate_memory(newargs);
      deallocate_memory(args);
      return;
    }
    if (size != strlen(newargs[2])) {
      cout << "Invalid argument" << endl;
      // log command
      log_command(buffer, true, safe_mode, INVALID_ARGUMENT);
      deallocate_memory(newargs);
      deallocate_memory(args);
      return;
    }
    // Give the terminal control to the Process
    tcsetpgrp(STDIN_FILENO, process_to_continue);
    if (kill(process_to_continue, SIGCONT) == 0) {
      cout << "[" << process_to_continue << "]" << " - Resumed" << endl;
      state_change(process_to_continue, "Running");
      wait_for_child(buffer, process_to_continue, shell_pgid);
    } else {
      cout << "[" << process_to_continue << "]" << " - Does not exist" << endl;
      // log command
      log_command(buffer, true, safe_mode, 1);
    }
    deallocate_memory(newargs);
    deallocate_memory(args);
    return;
  }
  cout << "Invalid Syntax" << endl;
  // log command
  log_command(buffer, true, safe_mode, SYNTAX_ERROR);
  deallocate_memory(newargs);
  deallocate_memory(args);
  return;
}

void handle_bg_command(char **newargs, char *buffer) {
  if (check_bg_execution()) {
    cout << "No job control\n";
    // log command
    log_command(buffer, true, safe_mode, NO_JOB_CONTROL);
    deallocate_memory(newargs);
    deallocate_memory(args);
    return;
  } else if (newargs[1] and strcmp(newargs[1], "%") == 0 and newargs[2] and
             newargs[3] == NULL) {
    size_t size;
    int process_to_continue;
    try {
      process_to_continue = stoi(newargs[2], &size);
    } catch (const exception &e) {
      cout << "Invalid argument" << endl;
      // log command
      log_command(buffer, true, safe_mode, INVALID_ARGUMENT);
      deallocate_memory(newargs);
      deallocate_memory(args);
      return;
    }
    if (size != strlen(newargs[2])) {
      cout << "Invalid argument" << endl;
      // log command
      log_command(buffer, true, safe_mode, INVALID_ARGUMENT);
      deallocate_memory(newargs);
      deallocate_memory(args);
      return;
    }
    // Resume the background job
    if (kill(process_to_continue, SIGCONT) == 0) {
      cout << "[" << process_to_continue << "]" << " - Resumed" << endl;
      state_change(process_to_continue, "Running");
      // log command
      log_command(buffer, true, safe_mode, 0);
      deallocate_memory(newargs);
      deallocate_memory(args);
      return;
    } else {
      cout << "[" << process_to_continue << "]" << " - Does not exist" << endl;
      // log command
      log_command(buffer, true, safe_mode, 1);
      deallocate_memory(newargs);
      deallocate_memory(args);
      return;
    }
  }
  cout << "Invalid Syntax" << endl;
  // log command
  log_command(buffer, true, safe_mode, SYNTAX_ERROR);
  deallocate_memory(newargs);
  deallocate_memory(args);
}

void set_sigchld_block(bool block) {
  sigset_t signals;
  sigemptyset(&signals);
  sigaddset(&signals, SIGCHLD);
  sigprocmask(block ? SIG_BLOCK : SIG_UNBLOCK, &signals, nullptr);
}
// Main function
int main() {
  // Ignore these signals to prevent termination of shell
  signal(SIGINT, SIG_IGN);
  signal(SIGTTOU, SIG_IGN);
  signal(SIGTSTP, SIG_IGN);
  // Set up the signal handler for SIGCHLD
  struct sigaction sa;
  sa.sa_sigaction = handler;
  sa.sa_flags = SA_SIGINFO | SA_RESTART;
  sigemptyset(&sa.sa_mask);
  sigaction(SIGCHLD, &sa, NULL);
  // Save shell's process group ID
  pid_t shell_pgid = getpgrp();
  // Take control of the terminal
  tcsetpgrp(STDIN_FILENO, shell_pgid);
  // mark the start of session in logfile
  char log[] = "Session Started";
  log_command(log, true, safe_mode);

  while (1) {
    char buffer[100];
    int n = user_input(buffer);
    if (n == 1)
      continue;
    buffer[n - 1] = '\0';
    if (strcmp(buffer, "exit") == 0){
      cout<<"Exiting shell...\n";
      exit(0);
    }
    args = tokenise(
        buffer); //  Tokenize the input buffer into individual arguments
    int codes = check_errors(args);
    if (codes != SUCCESS) {
      print_errors(codes);
      // log command
      log_command(buffer, true, safe_mode, codes);
      continue;
    }

    // Handle heredoc only if there are no pipes in the command
    int rdfd = -1;
    if (count_pipes() == 0)
      rdfd = heredoc(args);
    char **newargs = fetch_command(0, NULL);
    stripquotes(newargs); // strip the quotes from the program's arguments
    // Block SIGCHLD untill command is completed
    set_sigchld_block(true);
    // Handle cd command
    if (newargs[0] and strcmp(newargs[0], "cd") == 0) {
      handle_cd_command(newargs, buffer);
      set_sigchld_block(false);
      continue;
    }
    // handle shell stats command
    if (newargs[0] and strcmp(newargs[0], "stats") == 0) {
      handle_stats_command(newargs, buffer);
      set_sigchld_block(false);
      continue;
    }

    // handle safe mode command
    if (newargs[0] and strcmp(newargs[0], "safe") == 0) {
      handle_safemode_command(newargs, buffer);
      set_sigchld_block(false);
      continue;
    }

    // handle fg command
    else if (newargs[0] and strcmp(newargs[0], "fg") == 0) {
      handle_fg_command(newargs, buffer, shell_pgid);
      set_sigchld_block(false);
      continue;
    }

    // handle bg command
    else if (newargs[0] and strcmp(newargs[0], "bg") == 0) {
      handle_bg_command(newargs, buffer);
      set_sigchld_block(false);
      continue;
    }

    bool is_command_backgrounded =
        check_bg_execution(); // Flag to indicate whether a command is
                              // backgrounded

    int id = fork(); // Fork child process
    if (id == 0) {
      // child process
      // Restore the signals to default their default behaviour
      signal(SIGINT, SIG_DFL);
      signal(SIGTSTP, SIG_DFL);
      setpgid(0, 0); // Put the child into a new process group
      if (!is_command_backgrounded and newargs[0]) {
        signal(SIGTTOU, SIG_IGN);
        tcsetpgrp(STDIN_FILENO, 0); // Give the terminal control to the child
      }
      if (count_pipes() > 0) {
        pipe_execution();
        deallocate_memory(args);
        deallocate_memory(newargs);
        exit(SUCCESS);
      }
      // Perform the I/O redirection for child
      inout_redirection(args);
      // Perform heredoc redirection if it appears after I/O redirection
      if (rdfd != -1 and isheredoclater(args)) {
        dup2(rdfd, STDIN_FILENO);
        close(rdfd);
      }
      bool command_successful =
          false; // Flag to check whether the command is successful; NULL
                 // command is also considered successful
      if (newargs[0] == NULL)
        command_successful = true;
      else if (strcmp(newargs[0], "jobs") == 0) {
        printjobs();
        command_successful = true;
      } else {
        if (!safe_mode or safe_to_execute(newargs))
          execvp(newargs[0], newargs);
        else {
          deallocate_memory(newargs);
          deallocate_memory(args);
          exit(NOT_SAFE);
        }
      }
      deallocate_memory(newargs);
      deallocate_memory(args);
      if (command_successful)
        exit(SUCCESS);
      else
        exit(COMMAND_NOT_FOUND);
    }

    // parent process
    setpgid(id, id); // Put the child to a new process group
    if (!is_command_backgrounded) {
      // forground job
      tcsetpgrp(STDIN_FILENO, id); // Give terminal control to the Child Process
      wait_for_child(buffer, id, shell_pgid);
      set_sigchld_block(false);
    } else {
      // background job
      state_change(id, "Running");
      // log command
      log_command(buffer, true, safe_mode);
      set_sigchld_block(false);
      cout << "BG: " << "[" << id << "]" << endl;
    }
    deallocate_memory(newargs);
    deallocate_memory(args);
  }
}
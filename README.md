# Custom Shell in C++

A lightweight, C++-based shell that mimics real Unix-like shell behavior. Includes custom features like safe mode, command logging with custom exit status and shell usage stats

## 🚀 Features

- Command parsing & execution
- Foreground/background job control (`fg`, `bg`, `jobs`)
- Input/output redirection (`<`, `>`, `>>`, `<<`)
- Signal handling (e.g., `SIGINT`, `SIGTSTP`, `SIGCHLD`)
- Pipe support for commands
- Built-in commands: `cd`, `exit`, `shellstats`, `safe_mode`
- Command logging with success/failure status
- Safe mode to block sensitive commands
- Quote parsing support (`"..."`, `'...'`)
- Heredoc implementation via FIFO

## 🧠 Unique Additions

- **Safe Mode**: Toggle to restrict potentially dangerous commands
- **ShellStats**: Tracks shell usage and failures
- **Command Logging**: Each command's mode and status is saved
- **Custom quote parsing**: Handles multi-word arguments with spaces
- **Memory-safe implementation**: Avoids leaks and double frees

## ⚠️ Limitations

- No piping for built-in commands (by design)
- No support for logical operators (`&&`, `||`)
- No globbing (e.g., `*.txt`)
- No auto-completion/history features

## 🛠️ Build Instructions

```bash
g++ src/shell.cpp -o shell
./shell


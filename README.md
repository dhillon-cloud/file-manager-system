# File Manager System Using C

A menu-driven console file manager written in C. It works on the real files and folders of your computer, using C file handling and directory functions.

Mini-project for Software Development Fundamentals Lab-1, odd semester 2026, Jaypee Institute of Information Technology.

![Main menu](screenshots/main-menu.png)

## Features

| Option | Feature | Details |
| --- | --- | --- |
| 1 | List files and folders | Sort by name, size, date or type; show hidden files |
| 2 | Change directory | Relative or absolute path, `..`, `~` |
| 3 | Create file | Overwrite or append if the file exists |
| 4 | Create folder | |
| 5 | View file | Paged text view, hex preview for binary files |
| 6 | Copy file | Asks before overwriting |
| 7 | Move / rename | |
| 8 | Delete file or folder | Asks first; a non-empty folder needs `YES` |
| 9 | Search by name | Plain text or wildcards, including sub-folders |
| 10 | File information | Size, type, permissions, time stamps |
| 11 | Directory tree | Up to 10 levels deep |

**Note:** deleted items do not go to the Recycle Bin.

## Build and run

You need `gcc` (Linux, macOS, or MinGW on Windows).

```bash
make
make run
```

Without `make`:

```bash
gcc -Wall -Wextra -std=c99 -o file_manager file_manager.c
./file_manager
```

Optional arguments: `--no-color`, `--color`, `--no-clear`, `--help` and a start folder.

## Tests

```bash
make test
```

Needs Python 3 and `gcc`. The script compiles the program, types input into it and checks the screen output and the files on disk. Each test runs in its own temporary folder.

## C concepts used

- **Structures:** `FileEntry`, `DirList`, `AppState`, `TreeStats`, `TextBuf`
- **Arrays and pointers:** menu items, character buffers, string helpers
- **Function pointers:** comparison functions passed to `qsort`
- **File handling:** `fopen`, `fread`, `fwrite`, `rename`, `remove`
- **Directories and recursion:** `opendir`, `readdir`, `stat`, folder search and tree view
- **Dynamic memory:** `malloc`, `realloc`, `free`

## Screenshots

### File listing

![File listing](screenshots/file-listing.png)

### Create, copy, move and delete

![File operations](screenshots/file-operations.png)

### Directory tree

![Directory tree](screenshots/directory-tree.png)

## Documentation

[Project report (PDF)](project-report.pdf)

## License

[MIT](LICENSE)

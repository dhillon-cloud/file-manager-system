/*
 * ============================================================================
 *  FILE MANAGER SYSTEM USING C
 * ============================================================================
 *  Course       : 24B15CS111 - Software Development Fundamentals Lab-1
 *  Project      : Mini-Project (PBL), Odd Semester 2026
 *  Institute    : Jaypee Institute of Information Technology
 *  Team         : Amandeep Singh
 *  Submitted to : Professor Aparna Arya
 * ----------------------------------------------------------------------------
 *  DESCRIPTION
 *    A menu-driven, console based file manager written in standard C. It works
 *    directly on the real files and folders of the computer by using C file
 *    handling (fopen, fread, fwrite ...) and directory handling (opendir,
 *    readdir, stat, chdir, mkdir ...).
 *
 *  MENU OPTIONS
 *     1  List Files and Directories  - sorted table with size and modified time
 *     2  Change Directory            - absolute, relative, "..", "~"
 *     3  Create File                 - type the content, overwrite or append
 *     4  Create Folder
 *     5  View File                   - paged text viewer, hex view for binary
 *     6  Copy File                   - buffered block copy with overwrite check
 *     7  Move / Rename               - rename() with copy+delete fallback
 *     8  Delete File / Folder        - confirmation, recursive folder delete
 *     9  Search Files by Name        - substring or wildcard, sub-folders too
 *    10  Display File Information    - size, type, permissions, time stamps
 *    11  Directory Tree View         - extra feature (recursion)
 *     0  Exit
 *
 *  C CONCEPTS USED AND WHERE TO FIND THEM
 *    Structures ........ FileEntry, DirList, AppState, TreeStats, TextBuf
 *    Arrays ............ MENU_ITEMS[], char buffers, comparers[], units[]
 *    Pointers .......... fm_trim(), fm_basename(), fm_wildcard_match(), every
 *                        function that receives a buffer or a structure
 *    Functions ......... every feature is a separate function (modular design)
 *    Function pointers . comparers[] table used by qsort() in fm_sort_list()
 *    File handling ..... fm_copy_data(), fm_action_view(), fm_action_create_file()
 *    Directory handling  fm_load_directory(), fm_scan_tree(), fm_delete_tree()
 *    String handling ... fm_stricmp(), fm_contains_ci(), fm_join_path() ...
 *    Dynamic memory .... fm_dirlist_add() (realloc), TextBuf (realloc), copy buffer
 *    Sorting ........... qsort() with four comparison functions
 *    Time handling ..... fm_format_time() (localtime + strftime), clock()
 *    Recursion ......... fm_search_dir(), fm_tree_dir(), fm_delete_tree()
 *    Error handling .... every system call is checked; errno + strerror()
 *
 *  BUILD AND RUN
 *    Linux / macOS :  gcc -Wall -Wextra -std=c99 -o file_manager file_manager.c
 *                     ./file_manager
 *    Windows (MinGW):  gcc -Wall -Wextra -std=c99 -o file_manager.exe file_manager.c
 *                     file_manager.exe
 *    Code::Blocks / Dev-C++ / VS Code: open this single file and press Build & Run.
 *
 *  COMMAND LINE OPTIONS (all optional)
 *    file_manager [--no-color] [--color] [--no-clear] [--help] [start_folder]
 * ============================================================================
 */

/* ===========================================================================
 *  1. PLATFORM SET-UP  (must appear before the first #include)
 * =========================================================================== */
#ifdef _WIN32
    #ifndef __USE_MINGW_ANSI_STDIO
        #define __USE_MINGW_ANSI_STDIO 1       /* correct %lld output on MinGW */
    #endif
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #ifndef _CRT_SECURE_NO_WARNINGS
        #define _CRT_SECURE_NO_WARNINGS
    #endif
#else
    #ifndef _XOPEN_SOURCE
        #define _XOPEN_SOURCE 700              /* exposes lstat(), realpath() */
    #endif
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <time.h>
#include <stdarg.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <dirent.h>

#ifdef _WIN32
    #include <direct.h>                        /* _getcwd, _chdir, _mkdir ... */
    #include <io.h>                            /* _isatty, _chmod             */
    #include <windows.h>                       /* console colour support      */
    #define FM_IS_SEP(c)  ((c) == '/' || (c) == '\\')
    #define FM_SEP        '\\'
    #define fm_lstat      stat                 /* Windows has no symbolic-link lstat */
    #ifndef S_ISDIR
        #define S_ISDIR(m) (((m) & _S_IFMT) == _S_IFDIR)
    #endif
    #ifndef S_ISREG
        #define S_ISREG(m) (((m) & _S_IFMT) == _S_IFREG)
    #endif
    #ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
        #define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
    #endif
#else
    #include <unistd.h>                        /* getcwd, chdir, rmdir, isatty */
    #define FM_IS_SEP(c)  ((c) == '/')
    #define FM_SEP        '/'
    #define fm_lstat      lstat
#endif

#ifndef ELOOP
    #define ELOOP EINVAL                       /* very old MinGW headers lack ELOOP */
#endif

/* ===========================================================================
 *  2. CONSTANTS AND DATA TYPES
 * =========================================================================== */
#define FM_PATH_MAX     2048        /* longest path handled                    */
#define FM_NAME_MAX     300         /* longest single file name                */
#define FM_INPUT_MAX    1024        /* size of every input buffer              */
#define FM_WIDTH        76          /* width of banners and rules              */
#define FM_NAME_COL     30          /* width of the name column in the listing */
#define FM_PAGE_LINES   20          /* lines per page in the file viewer       */
#define FM_COPY_BUF     65536       /* bytes copied per read/write             */
#define FM_MAX_DEPTH    64          /* recursion limit for folder walks        */
#define FM_SHOW_HITS    200         /* most search results printed             */
#define FM_LIST_PAGE    25          /* rows per page in the folder listing     */
#define FM_TREE_LIMIT   1000        /* most entries printed by the tree view   */
#define FM_COUNT_LIMIT  52428800LL  /* do not count words in files above 50 MB */

/* ANSI colour codes (used only when the terminal supports them) */
#define CLR_RESET   "\033[0m"
#define CLR_BOLD    "\033[1m"
#define CLR_DIM     "\033[2m"
#define CLR_RED     "\033[1;31m"
#define CLR_GREEN   "\033[1;32m"
#define CLR_YELLOW  "\033[1;33m"
#define CLR_BLUE    "\033[1;34m"
#define CLR_MAGENTA "\033[35m"
#define CLR_CYAN    "\033[36m"

/* Kind of a directory entry */
typedef enum { FM_TYPE_FILE = 0, FM_TYPE_DIR, FM_TYPE_LINK, FM_TYPE_OTHER } EntryType;

/* Sort keys offered in the listing */
typedef enum { SORT_NAME = 0, SORT_SIZE, SORT_DATE, SORT_TYPE } SortKey;

/* One file or folder inside a directory */
typedef struct {
    char       name[FM_NAME_MAX];   /* name only, without the path            */
    EntryType  type;                /* file, folder, link or other            */
    long long  size;                /* size in bytes (0 for folders)          */
    time_t     mtime;               /* last modification time                 */
} FileEntry;

/* Growable array of FileEntry records (dynamic memory) */
typedef struct {
    FileEntry *items;               /* heap array, grown with realloc()       */
    int        count;               /* entries stored                         */
    int        capacity;            /* entries that fit before growing        */
} DirList;

/* Settings that live for the whole session */
typedef struct {
    char     cwd[FM_PATH_MAX];      /* current working directory              */
    SortKey  sort_key;              /* column used for sorting                */
    int      sort_desc;             /* 1 = descending order                   */
    int      show_hidden;           /* 1 = show names starting with a dot     */
} AppState;

/* Totals collected while walking a folder tree */
typedef struct {
    long       files;
    long       dirs;
    long long  bytes;
    int        truncated;           /* 1 when the tree view stopped at FM_TREE_LIMIT */
} TreeStats;

/* Text typed by the user while creating a file (grows as needed) */
typedef struct {
    char   *data;
    size_t  len;
    size_t  cap;
    long    lines;
} TextBuf;

/* Everything the recursive search needs to remember */
typedef struct {
    const char *pattern;            /* text or wildcard typed by the user     */
    int         use_wildcard;       /* 1 when pattern contains * or ?         */
    int         recursive;          /* 1 = also search sub-folders            */
    int         show_hidden;        /* 1 = include hidden names               */
    long        matches;            /* number of matches found                */
    long        printed;            /* number of matches shown on screen      */
    long        folders_scanned;
    long        items_scanned;
} SearchCtx;

/* Menu captions - an array of strings (option number = index + 1) */
static const char *const MENU_ITEMS[] = {
    "List Files and Directories",
    "Change Directory",
    "Create File",
    "Create Folder",
    "View File",
    "Copy File",
    "Move / Rename",
    "Delete File / Folder",
    "Search Files by Name",
    "Display File Information",
    "Directory Tree View"
};
#define MENU_COUNT ((int)(sizeof MENU_ITEMS / sizeof MENU_ITEMS[0]))

/* Terminal capabilities, decided once in main() */
static int g_color     = 0;         /* 1 = print ANSI colours                  */
static int g_clear     = 0;         /* 1 = clear the screen before the menu    */
static int g_stdin_tty = 1;         /* 0 = input is redirected, so echo it     */

/* ===========================================================================
 *  3. PLATFORM LAYER  (the only place where Windows and Linux differ)
 * =========================================================================== */

/* Returns the current working directory in buf (NULL on failure). */
static char *fm_getcwd(char *buf, size_t size)
{
#ifdef _WIN32
    return _getcwd(buf, (int)size);
#else
    return getcwd(buf, size);
#endif
}

/* Changes the current directory. Returns 0 on success. */
static int fm_chdir(const char *path)
{
#ifdef _WIN32
    return _chdir(path);
#else
    return chdir(path);
#endif
}

/* Creates a folder. Returns 0 on success. */
static int fm_mkdir(const char *path)
{
#ifdef _WIN32
    return _mkdir(path);
#else
    return mkdir(path, 0777);
#endif
}

/* Removes an EMPTY folder. Returns 0 on success. */
static int fm_rmdir(const char *path)
{
#ifdef _WIN32
    return _rmdir(path);
#else
    return rmdir(path);
#endif
}

/* Removes a file; on Windows also clears the read-only flag when needed. */
static int fm_remove_file(const char *path)
{
    if (remove(path) == 0) return 0;
#ifdef _WIN32
    if (errno == EACCES) {
        _chmod(path, _S_IREAD | _S_IWRITE);
        return (remove(path) == 0) ? 0 : -1;
    }
#endif
    return -1;
}

/* 1 when standard output is a real terminal, 0 when redirected to a file. */
static int fm_stdout_is_tty(void)
{
#ifdef _WIN32
    return _isatty(_fileno(stdout));
#else
    return isatty(fileno(stdout));
#endif
}

/* 1 when standard input is a real keyboard, 0 when it is redirected. */
static int fm_stdin_is_tty(void)
{
#ifdef _WIN32
    return _isatty(_fileno(stdin));
#else
    return isatty(fileno(stdin));
#endif
}

/* Turns on ANSI colour support. Returns 1 if colours can be used. */
static int fm_enable_colors(void)
{
#ifdef _WIN32
    HANDLE console = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD  mode = 0;
    if (console == INVALID_HANDLE_VALUE || !GetConsoleMode(console, &mode)) return 0;
    return SetConsoleMode(console, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING) != 0;
#else
    return 1;
#endif
}

/* Clears the screen (only when running in an interactive terminal). */
static void fm_clear_screen(void)
{
    if (!g_clear) return;
#ifdef _WIN32
    if (system("cls") != 0) { /* nothing to do if it fails */ }
#else
    printf("\033[2J\033[H");
#endif
    fflush(stdout);
}

/* ===========================================================================
 *  4. CONSOLE OUTPUT HELPERS  (colours, banners, status messages)
 * =========================================================================== */
#if defined(__GNUC__)
    #define FM_PRINTF_LIKE(f, a) __attribute__((format(printf, f, a)))
#else
    #define FM_PRINTF_LIKE(f, a)
#endif

/* Returns the colour code when colours are on, otherwise an empty string. */
static const char *fm_col(const char *code)
{
    return g_color ? code : "";
}

/* Prints "[TAG] message" - shared by the four status functions below. */
static void fm_vmessage(const char *tag, const char *color, const char *fmt, va_list ap)
{
    printf(" %s%s%s ", fm_col(color), tag, fm_col(CLR_RESET));
    vprintf(fmt, ap);
    putchar('\n');
}

static void fm_ok(const char *fmt, ...) FM_PRINTF_LIKE(1, 2);
static void fm_ok(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    fm_vmessage("[OK]", CLR_GREEN, fmt, ap);
    va_end(ap);
}

static void fm_error(const char *fmt, ...) FM_PRINTF_LIKE(1, 2);
static void fm_error(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    fm_vmessage("[ERROR]", CLR_RED, fmt, ap);
    va_end(ap);
}

static void fm_warn(const char *fmt, ...) FM_PRINTF_LIKE(1, 2);
static void fm_warn(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    fm_vmessage("[WARNING]", CLR_YELLOW, fmt, ap);
    va_end(ap);
}

static void fm_info(const char *fmt, ...) FM_PRINTF_LIKE(1, 2);
static void fm_info(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    fm_vmessage("[INFO]", CLR_CYAN, fmt, ap);
    va_end(ap);
}

/* Prints a horizontal line made of 'ch'. */
static void fm_rule(char ch)
{
    int i;
    printf("%s", fm_col(CLR_CYAN));
    for (i = 0; i < FM_WIDTH; i++) putchar(ch);
    printf("%s\n", fm_col(CLR_RESET));
}

/* Prints one line of text centred inside the banner width. */
static void fm_center(const char *text, const char *color)
{
    int pad = (FM_WIDTH - (int)strlen(text)) / 2;
    if (pad < 0) pad = 0;
    printf("%*s%s%s%s\n", pad, "", fm_col(color), text, fm_col(CLR_RESET));
}

/* Prints the banner shown at the top of every feature. */
static void fm_title(const char *text)
{
    putchar('\n');
    fm_rule('=');
    fm_center(text, CLR_BOLD);
    fm_rule('=');
}

/* ===========================================================================
 *  5. STRING HELPERS  (pointer and string manipulation)
 * =========================================================================== */

/* Removes leading and trailing white space from s (in place). */
static void fm_trim(char *s)
{
    char *start = s;
    char *end;

    while (*start != '\0' && isspace((unsigned char)*start)) start++;
    if (start != s) memmove(s, start, strlen(start) + 1);

    end = s + strlen(s);
    while (end > s && isspace((unsigned char)end[-1])) *--end = '\0';
}

/* Removes one pair of quotes around s, e.g. a path pasted as "C:\my file.txt". */
static void fm_strip_quotes(char *s)
{
    size_t len = strlen(s);
    if (len >= 2 && ((s[0] == '"' && s[len - 1] == '"') ||
                     (s[0] == '\'' && s[len - 1] == '\''))) {
        memmove(s, s + 1, len - 2);
        s[len - 2] = '\0';
    }
}

/* Removes trailing path separators ("docs/" becomes "docs"). */
static void fm_strip_trailing_sep(char *s)
{
    size_t len = strlen(s);
    while (len > 1 && FM_IS_SEP(s[len - 1]) && !(len == 3 && s[1] == ':')) {
        s[--len] = '\0';
    }
}

/* Case-insensitive string comparison (like strcmp, but ignores letter case). */
static int fm_stricmp(const char *a, const char *b)
{
    while (*a != '\0' && *b != '\0') {
        int ca = tolower((unsigned char)*a);
        int cb = tolower((unsigned char)*b);
        if (ca != cb) return ca - cb;
        a++;
        b++;
    }
    return tolower((unsigned char)*a) - tolower((unsigned char)*b);
}

/* 1 when 'text' contains 'needle' (ignoring letter case). */
static int fm_contains_ci(const char *text, const char *needle)
{
    size_t n = strlen(needle);
    size_t i;

    if (n == 0) return 1;
    for (; *text != '\0'; text++) {
        i = 0;
        while (i < n && text[i] != '\0' &&
               tolower((unsigned char)text[i]) == tolower((unsigned char)needle[i])) {
            i++;
        }
        if (i == n) return 1;
    }
    return 0;
}

/* Wildcard match: '*' = any characters, '?' = any one character (no case). */
static int fm_wildcard_match(const char *pat, const char *s)
{
    const char *star = NULL;        /* position of the last '*' in the pattern */
    const char *mark = NULL;        /* text position matched by that '*'       */

    while (*s != '\0') {
        if (*pat == '*') {
            star = pat++;
            mark = s;
        } else if (*pat == '?' ||
                   tolower((unsigned char)*pat) == tolower((unsigned char)*s)) {
            pat++;
            s++;
        } else if (star != NULL) {
            pat = star + 1;         /* let the '*' swallow one more character  */
            s = ++mark;
        } else {
            return 0;
        }
    }
    while (*pat == '*') pat++;
    return *pat == '\0';
}

/* Returns a pointer to the last component of a path ("a/b/c.txt" -> "c.txt"). */
static const char *fm_basename(const char *path)
{
    const char *p = path + strlen(path);
    while (p > path && !FM_IS_SEP(p[-1])) p--;
    return p;
}

/* Returns the extension without the dot ("c.txt" -> "txt", "README" -> ""). */
static const char *fm_extension(const char *name)
{
    const char *dot = strrchr(name, '.');
    if (dot == NULL || dot == name) return "";
    return dot + 1;
}

/* Copies src to dst; names longer than 'width' end with "...". */
static void fm_shorten(const char *src, char *dst, size_t dst_size, size_t width)
{
    if (strlen(src) <= width) snprintf(dst, dst_size, "%s", src);
    else                      snprintf(dst, dst_size, "%.*s...", (int)(width - 3), src);
}

/* Like fm_shorten, but keeps the END of the text ("...ts/project/src"). */
static void fm_shorten_left(const char *src, char *dst, size_t dst_size, size_t width)
{
    size_t len = strlen(src);
    if (len <= width) snprintf(dst, dst_size, "%s", src);
    else              snprintf(dst, dst_size, "...%s", src + (len - (width - 3)));
}

/* Copies the folder part of a full path into out ("/a/b/c.txt" -> "/a/b"). */
static void fm_parent_of(const char *full, char *out, size_t size)
{
    const char *base = fm_basename(full);
    size_t keep = (size_t)(base - full);

    if (keep > 1 && FM_IS_SEP(full[keep - 1]) && !(keep == 3 && full[1] == ':')) keep--;
    if (keep >= size) keep = size - 1;
    memcpy(out, full, keep);
    out[keep] = '\0';
    if (keep == 0) snprintf(out, size, "%s", ".");
}

/* Builds "dir/name" in out. Returns 0 on success, -1 if it does not fit. */
static int fm_join_path(char *out, size_t size, const char *dir, const char *name)
{
    size_t len = strlen(dir);
    int written;

    if (len > 0 && FM_IS_SEP(dir[len - 1])) {
        written = snprintf(out, size, "%s%s", dir, name);
    } else {
        written = snprintf(out, size, "%s%c%s", dir, FM_SEP, name);
    }
    return (written < 0 || (size_t)written >= size) ? -1 : 0;
}

/* 1 for "." and "..", the two special names found in every folder. */
static int fm_is_dot_name(const char *name)
{
    return strcmp(name, ".") == 0 || strcmp(name, "..") == 0;
}

/* Checks a NEW file or folder name (the last part of a path). Returns 1 if OK. */
static int fm_valid_name(const char *name)
{
#ifdef _WIN32
    static const char *const reserved[] = { "CON", "PRN", "AUX", "NUL", "COM1", "COM2",
                                            "COM3", "COM4", "LPT1", "LPT2", "LPT3" };
    const char *bad = "<>\"|?*:";
    char stem[FM_NAME_MAX];
    char *dot;
    size_t i;
#else
    const char *bad = "<>\"|?*";
#endif
    const unsigned char *p;

    if (name[0] == '\0' || fm_is_dot_name(name)) return 0;
    if (strlen(name) >= FM_NAME_MAX - 1) return 0;
    for (p = (const unsigned char *)name; *p != '\0'; p++) {
        if (*p < 32 || strchr(bad, *p) != NULL) return 0;
    }
#ifdef _WIN32
    snprintf(stem, sizeof stem, "%s", name);
    dot = strchr(stem, '.');
    if (dot != NULL) *dot = '\0';
    for (i = 0; i < sizeof reserved / sizeof reserved[0]; i++) {
        if (fm_stricmp(stem, reserved[i]) == 0) return 0;
    }
#endif
    return 1;
}

/* ===========================================================================
 *  6. FORMATTING HELPERS  (sizes, dates, permissions)
 * =========================================================================== */

/* Turns a byte count into text such as "512 B", "1.5 KB" or "2.3 MB". */
static void fm_human_size(long long bytes, char *out, size_t size)
{
    static const char *const units[] = { "B", "KB", "MB", "GB", "TB" };
    double value = (double)bytes;
    int u = 0;

    while (value >= 1024.0 && u < 4) {
        value /= 1024.0;
        u++;
    }
    if (u == 0) snprintf(out, size, "%lld B", bytes);
    else        snprintf(out, size, "%.1f %s", value, units[u]);
}

/* Like fm_human_size, but also shows the exact byte count: "2048 bytes (2.0 KB)". */
static void fm_size_detail(long long bytes, char *out, size_t size)
{
    char human[16];

    if (bytes < 1024) {
        snprintf(out, size, "%lld bytes", bytes);
    } else {
        fm_human_size(bytes, human, sizeof human);
        snprintf(out, size, "%lld bytes (%s)", bytes, human);
    }
}

/* Formats a time_t as text using the local time zone. */
static void fm_format_time(time_t t, int with_seconds, char *out, size_t size)
{
    struct tm *local = localtime(&t);
    if (local == NULL) {
        snprintf(out, size, "unknown");
        return;
    }
    strftime(out, size, with_seconds ? "%Y-%m-%d %H:%M:%S" : "%Y-%m-%d %H:%M", local);
}

/* Writes the permission bits as text: "rwxr-xr-x (0755)" or "Read/Write". */
static void fm_perm_string(unsigned int mode, char *out, size_t size)
{
#ifdef _WIN32
    snprintf(out, size, "%s", (mode & _S_IWRITE) ? "Read/Write" : "Read-only");
#else
    static const char symbols[] = "rwxrwxrwx";
    char text[10];
    int i;

    for (i = 0; i < 9; i++) text[i] = (mode & (1u << (8 - i))) ? symbols[i] : '-';
    text[9] = '\0';
    snprintf(out, size, "%s (0%o)", text, mode & 0777u);
#endif
}

/* ===========================================================================
 *  7. INPUT HELPERS  (safe line reading, prompts, confirmations)
 * =========================================================================== */

/*
 * Reads one line from the keyboard into buf and removes the line break and
 * surrounding spaces. Letters beyond the buffer size are discarded.
 * Returns 1 on success and 0 when the input has ended (end of file).
 */
static int fm_read_line(char *buf, size_t size)
{
    size_t len;

    if (fgets(buf, (int)size, stdin) == NULL) {
        buf[0] = '\0';
        return 0;
    }
    len = strlen(buf);
    if (len > 0 && buf[len - 1] == '\n') {
        buf[--len] = '\0';
    } else if (!feof(stdin)) {
        int c;
        while ((c = getchar()) != '\n' && c != EOF) { /* throw away the rest */ }
    }
    fm_trim(buf);
    if (!g_stdin_tty) printf("%s\n", buf);          /* echo when input is piped */
    return 1;
}

/* Shows a prompt and reads the answer. Returns 0 at end of input. */
static int fm_prompt(const char *label, char *buf, size_t size)
{
    printf("%s%s%s", fm_col(CLR_YELLOW), label, fm_col(CLR_RESET));
    fflush(stdout);
    return fm_read_line(buf, size);
}

/* Asks a yes/no question. Pressing Enter selects the default answer. */
static int fm_confirm(const char *question, int default_yes)
{
    char answer[FM_INPUT_MAX];

    for (;;) {
        printf(" %s%s %s%s ", fm_col(CLR_YELLOW), question,
               default_yes ? "[Y/n]:" : "[y/N]:", fm_col(CLR_RESET));
        fflush(stdout);
        if (!fm_read_line(answer, sizeof answer)) return 0;
        if (answer[0] == '\0') return default_yes;
        if (fm_stricmp(answer, "y") == 0 || fm_stricmp(answer, "yes") == 0) return 1;
        if (fm_stricmp(answer, "n") == 0 || fm_stricmp(answer, "no") == 0)  return 0;
        fm_warn("Please answer with y or n.");
    }
}

/* Waits for the user to press Enter so the result can be read. */
static void fm_pause(void)
{
    char tmp[FM_INPUT_MAX];
    printf("\n %sPress Enter to continue...%s", fm_col(CLR_DIM), fm_col(CLR_RESET));
    fflush(stdout);
    fm_read_line(tmp, sizeof tmp);
}

/* Reads a path-like answer: trims it and removes pasted quotes. 0 = cancelled. */
static int fm_ask_path(const char *label, char *buf, size_t size)
{
    if (!fm_prompt(label, buf, size) || buf[0] == '\0') {
        fm_info("Cancelled - nothing was changed.");
        return 0;
    }
    fm_strip_quotes(buf);
    return 1;
}

/* ===========================================================================
 *  8. FILE-SYSTEM HELPERS
 * =========================================================================== */

/* Stores the current directory in app->cwd. */
static void fm_refresh_cwd(AppState *app)
{
    if (fm_getcwd(app->cwd, sizeof app->cwd) == NULL) {
        snprintf(app->cwd, sizeof app->cwd, "(unknown)");
    }
}

/* 1 when something (file, folder or link) exists at path. */
static int fm_path_exists(const char *path)
{
    struct stat st;
    return fm_lstat(path, &st) == 0;
}

/* 1 when path is an existing folder. */
static int fm_is_dir(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

/* Converts path to an absolute path. Returns 1 on success. */
static int fm_full_path(const char *path, char *out, size_t size)
{
#ifdef _WIN32
    return _fullpath(out, path, size) != NULL;
#else
    char *resolved = realpath(path, NULL);
    char cwd[FM_PATH_MAX];
    int n;

    if (resolved != NULL) {
        n = snprintf(out, size, "%s", resolved);
        free(resolved);
    } else if (path[0] == '/') {
        n = snprintf(out, size, "%s", path);
    } else if (getcwd(cwd, sizeof cwd) != NULL) {
        n = snprintf(out, size, "%s/%s", cwd, path);
    } else {
        return 0;
    }
    return n >= 0 && (size_t)n < size;
#endif
}

/* 1 when both paths lead to the very same file or folder. */
static int fm_same_file(const char *a, const char *b)
{
    struct stat sa, sb;
#ifdef _WIN32
    char fa[FM_PATH_MAX], fb[FM_PATH_MAX];
#endif
    if (stat(a, &sa) != 0 || stat(b, &sb) != 0) return 0;
#ifdef _WIN32
    if (!fm_full_path(a, fa, sizeof fa) || !fm_full_path(b, fb, sizeof fb)) return 0;
    return fm_stricmp(fa, fb) == 0;
#else
    return sa.st_dev == sb.st_dev && sa.st_ino == sb.st_ino;
#endif
}

/* 1 when both paths are stored in the same folder. */
static int fm_same_parent(const char *a, const char *b)
{
    char fa[FM_PATH_MAX], fb[FM_PATH_MAX], pa[FM_PATH_MAX], pb[FM_PATH_MAX];

    if (!fm_full_path(a, fa, sizeof fa) || !fm_full_path(b, fb, sizeof fb)) return 0;
    fm_parent_of(fa, pa, sizeof pa);
    fm_parent_of(fb, pb, sizeof pb);
    return fm_same_file(pa, pb);
}

/*
 * Works out the final path for a copy or move.
 *   - if 'typed' is an existing folder, the item keeps its name inside it
 *   - otherwise 'typed' itself is the new name
 * Returns 0 = placed inside an existing folder, 1 = typed name used,
 *        -1 = "folder/" was typed but that folder does not exist.
 */
static int fm_resolve_destination(const char *src, const char *typed, char *out, size_t size)
{
    char dest[FM_INPUT_MAX];
    size_t len = strlen(typed);
    int had_separator = (len > 0 && FM_IS_SEP(typed[len - 1]));

    snprintf(dest, sizeof dest, "%s", typed);
    fm_strip_trailing_sep(dest);

    if (fm_is_dir(dest)) {
        if (fm_join_path(out, size, dest, fm_basename(src)) != 0) return -1;
        return 0;
    }
    if (had_separator) return -1;
    snprintf(out, size, "%s", dest);
    return 1;
}

/* ===========================================================================
 *  9. DIRECTORY LIST  (dynamic array of structures + sorting)
 * =========================================================================== */

static void fm_dirlist_init(DirList *list)
{
    list->items = NULL;
    list->count = 0;
    list->capacity = 0;
}

static void fm_dirlist_free(DirList *list)
{
    free(list->items);
    fm_dirlist_init(list);
}

/* Appends one entry; doubles the array size when it is full. 0 = success. */
static int fm_dirlist_add(DirList *list, const FileEntry *entry)
{
    if (list->count == list->capacity) {
        int new_capacity = (list->capacity == 0) ? 32 : list->capacity * 2;
        FileEntry *bigger = (FileEntry *)realloc(list->items,
                                                 (size_t)new_capacity * sizeof(FileEntry));
        if (bigger == NULL) return -1;
        list->items = bigger;
        list->capacity = new_capacity;
    }
    list->items[list->count++] = *entry;
    return 0;
}

/*
 * Reads every entry of the folder 'path' into 'list' (directory handling).
 * "." and ".." are skipped; hidden names only when show_hidden is 1.
 * Returns 0 on success, -1 on failure (errno tells why).
 */
static int fm_load_directory(const char *path, DirList *list, int show_hidden)
{
    DIR *dir = opendir(path);
    struct dirent *de;
    struct stat st;
    FileEntry entry;
    char full[FM_PATH_MAX];

    if (dir == NULL) return -1;

    while ((de = readdir(dir)) != NULL) {
        if (fm_is_dot_name(de->d_name)) continue;
        if (!show_hidden && de->d_name[0] == '.') continue;
        if (fm_join_path(full, sizeof full, path, de->d_name) != 0) continue;
        if (fm_lstat(full, &st) != 0) continue;        /* vanished meanwhile */

        memset(&entry, 0, sizeof entry);
        snprintf(entry.name, sizeof entry.name, "%s", de->d_name);
        if (S_ISDIR(st.st_mode))      entry.type = FM_TYPE_DIR;
        else if (S_ISREG(st.st_mode)) entry.type = FM_TYPE_FILE;
#ifdef S_ISLNK
        else if (S_ISLNK(st.st_mode)) entry.type = FM_TYPE_LINK;
#endif
        else                          entry.type = FM_TYPE_OTHER;
        entry.size = (entry.type == FM_TYPE_DIR) ? 0 : (long long)st.st_size;
        entry.mtime = st.st_mtime;

        if (fm_dirlist_add(list, &entry) != 0) {
            closedir(dir);
            errno = ENOMEM;
            return -1;
        }
    }
    closedir(dir);
    return 0;
}

/* ---- comparison functions for qsort(): folders always come first ---------- */

static int cmp_folders_first(const FileEntry *a, const FileEntry *b)
{
    return (b->type == FM_TYPE_DIR) - (a->type == FM_TYPE_DIR);
}

static int cmp_by_name(const void *pa, const void *pb)
{
    const FileEntry *a = (const FileEntry *)pa;
    const FileEntry *b = (const FileEntry *)pb;
    int r = cmp_folders_first(a, b);

    if (r != 0) return r;
    r = fm_stricmp(a->name, b->name);
    return (r != 0) ? r : strcmp(a->name, b->name);
}

static int cmp_by_size(const void *pa, const void *pb)
{
    const FileEntry *a = (const FileEntry *)pa;
    const FileEntry *b = (const FileEntry *)pb;
    int r = cmp_folders_first(a, b);

    if (r != 0) return r;
    if (a->size != b->size) return (a->size < b->size) ? -1 : 1;
    return cmp_by_name(pa, pb);
}

static int cmp_by_date(const void *pa, const void *pb)
{
    const FileEntry *a = (const FileEntry *)pa;
    const FileEntry *b = (const FileEntry *)pb;
    int r = cmp_folders_first(a, b);

    if (r != 0) return r;
    if (a->mtime != b->mtime) return (a->mtime < b->mtime) ? -1 : 1;
    return cmp_by_name(pa, pb);
}

static int cmp_by_type(const void *pa, const void *pb)
{
    const FileEntry *a = (const FileEntry *)pa;
    const FileEntry *b = (const FileEntry *)pb;
    int r = cmp_folders_first(a, b);

    if (r != 0) return r;
    r = fm_stricmp(fm_extension(a->name), fm_extension(b->name));
    return (r != 0) ? r : cmp_by_name(pa, pb);
}

/* Reverses 'count' entries in place (used for descending order). */
static void fm_reverse_entries(FileEntry *first, int count)
{
    FileEntry *last = first + count - 1;
    FileEntry tmp;

    while (first < last) {
        tmp = *first;
        *first++ = *last;
        *last-- = tmp;
    }
}

/* Sorts the list; 'descending' flips the order inside folders and files. */
static void fm_sort_list(DirList *list, SortKey key, int descending)
{
    /* array of function pointers - one comparison function per sort key */
    static int (*const comparers[])(const void *, const void *) = {
        cmp_by_name, cmp_by_size, cmp_by_date, cmp_by_type
    };
    int folders = 0;
    int i;

    if (list->count < 2) return;
    qsort(list->items, (size_t)list->count, sizeof(FileEntry), comparers[key]);

    if (descending) {
        for (i = 0; i < list->count; i++) {
            if (list->items[i].type == FM_TYPE_DIR) folders++;
        }
        fm_reverse_entries(list->items, folders);
        fm_reverse_entries(list->items + folders, list->count - folders);
    }
}

/* ===========================================================================
 *  10. FOLDER-TREE HELPERS  (recursion)
 * =========================================================================== */

/* Counts the files, folders and bytes below 'path' (links are not followed). */
static void fm_scan_tree(const char *path, int depth, TreeStats *totals)
{
    DIR *dir;
    struct dirent *de;
    struct stat st;
    char child[FM_PATH_MAX];

    if (depth > FM_MAX_DEPTH) return;
    dir = opendir(path);
    if (dir == NULL) return;                           /* unreadable: skip it */

    while ((de = readdir(dir)) != NULL) {
        if (fm_is_dot_name(de->d_name)) continue;
        if (fm_join_path(child, sizeof child, path, de->d_name) != 0) continue;
        if (fm_lstat(child, &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) {
            totals->dirs++;
            fm_scan_tree(child, depth + 1, totals);
        } else {
            totals->files++;
            totals->bytes += (long long)st.st_size;
        }
    }
    closedir(dir);
}

/*
 * Deletes a file, or a folder together with everything inside it.
 * Symbolic links are removed, never followed. Returns 0 on success and -1 at
 * the first failure (errno tells why). 'files' and 'dirs' count what was removed.
 */
static int fm_delete_tree(const char *path, int depth, long *files, long *dirs)
{
    struct stat st;
    DirList list;
    char child[FM_PATH_MAX];
    int i, rc = 0;

    if (fm_lstat(path, &st) != 0) return -1;

    if (!S_ISDIR(st.st_mode)) {
        if (fm_remove_file(path) != 0) return -1;
        (*files)++;
        return 0;
    }
    if (depth > FM_MAX_DEPTH) {
        errno = ELOOP;
        return -1;
    }

    fm_dirlist_init(&list);
    if (fm_load_directory(path, &list, 1) != 0) return -1;
    for (i = 0; i < list.count && rc == 0; i++) {
        if (fm_join_path(child, sizeof child, path, list.items[i].name) != 0) {
            errno = ENAMETOOLONG;
            rc = -1;
        } else {
            rc = fm_delete_tree(child, depth + 1, files, dirs);
        }
    }
    {
        int saved = errno;
        fm_dirlist_free(&list);
        errno = saved;
    }
    if (rc != 0) return -1;
    if (fm_rmdir(path) != 0) return -1;
    (*dirs)++;
    return 0;
}

/* ===========================================================================
 *  11. FEATURE 1 - LIST FILES AND DIRECTORIES
 * =========================================================================== */

static const char *fm_sort_label(SortKey key)
{
    static const char *const labels[] = { "Name", "Size", "Date modified", "Type" };
    return labels[key];
}

static const char *fm_type_label(EntryType type)
{
    switch (type) {
        case FM_TYPE_DIR:  return "[DIR]";
        case FM_TYPE_FILE: return "[FILE]";
        case FM_TYPE_LINK: return "[LINK]";
        default:           return "[OTHER]";
    }
}

static const char *fm_type_color(EntryType type)
{
    switch (type) {
        case FM_TYPE_DIR:  return CLR_BLUE;
        case FM_TYPE_LINK: return CLR_CYAN;
        case FM_TYPE_FILE: return "";
        default:           return CLR_MAGENTA;
    }
}

/* Prints the table of entries (FM_LIST_PAGE rows at a time) and a short summary. */
static void fm_print_listing(const AppState *app, const DirList *list)
{
    int i, folders = 0, others = 0, stopped = 0;
    long long total = 0;
    char name[FM_NAME_MAX], size_text[64], time_text[32], reply[FM_INPUT_MAX];
    const FileEntry *e;

    for (i = 0; i < list->count; i++) {                  /* the totals cover the whole folder */
        if (list->items[i].type == FM_TYPE_DIR) {
            folders++;
        } else {
            others++;
            total += list->items[i].size;
        }
    }

    fm_title("LIST FILES AND DIRECTORIES");
    printf(" Location  : %s\n", app->cwd);
    printf(" Sorted by : %s (%s)    Hidden files: %s\n", fm_sort_label(app->sort_key),
           app->sort_desc ? "descending" : "ascending",
           app->show_hidden ? "shown" : "not shown");
    fm_rule('-');
    printf(" %4s  %-7s  %-*s  %10s  %s\n", "No.", "Type", FM_NAME_COL, "Name", "Size",
           "Last Modified");
    fm_rule('-');

    if (list->count == 0) printf(" (this folder is empty)\n");
    for (i = 0; i < list->count && !stopped; i++) {
        e = &list->items[i];
        fm_shorten(e->name, name, sizeof name, FM_NAME_COL);
        if (e->type == FM_TYPE_DIR) snprintf(size_text, sizeof size_text, "-");
        else                        fm_human_size(e->size, size_text, sizeof size_text);
        fm_format_time(e->mtime, 0, time_text, sizeof time_text);
        printf(" %4d  %s%-7s%s  %-*s  %10s  %s\n", i + 1, fm_col(fm_type_color(e->type)),
               fm_type_label(e->type), fm_col(CLR_RESET), FM_NAME_COL, name, size_text,
               time_text);

        if ((i + 1) % FM_LIST_PAGE == 0 && i + 1 < list->count) {   /* page is full */
            printf("%s -- %d of %d shown -- press Enter for more, or q + Enter to stop : %s",
                   fm_col(CLR_DIM), i + 1, list->count, fm_col(CLR_RESET));
            fflush(stdout);
            if (!fm_read_line(reply, sizeof reply) || tolower((unsigned char)reply[0]) == 'q') {
                stopped = 1;
            }
        }
    }
    fm_rule('-');
    if (stopped) fm_info("Listing stopped - %d more entries are not shown.", list->count - i);
    fm_human_size(total, size_text, sizeof size_text);
    printf(" Total: %d folder(s), %d file(s), %s in files\n", folders, others, size_text);
}

/* Menu option 1: shows the folder and lets the user change the sort order. */
static void fm_action_list(AppState *app)
{
    DirList list;
    char option[FM_INPUT_MAX];

    for (;;) {
        fm_dirlist_init(&list);
        fm_refresh_cwd(app);
        if (strcmp(app->cwd, "(unknown)") == 0) {
            fm_error("The current folder no longer exists. Use option 2 to go to another folder.");
            return;
        }
        if (fm_load_directory(".", &list, app->show_hidden) != 0) {
            fm_error("Cannot read this folder: %s", strerror(errno));
            fm_dirlist_free(&list);
            return;
        }
        fm_sort_list(&list, app->sort_key, app->sort_desc);
        fm_print_listing(app, &list);
        fm_dirlist_free(&list);

        printf("\n Sort by:  [N]ame  [S]ize  [D]ate  [T]ype   |   [R]everse   |"
               "   [H]idden on/off\n");
        if (!fm_prompt(" Choose an option or press Enter to go back: ", option, sizeof option)
            || option[0] == '\0') {
            return;
        }
        switch (tolower((unsigned char)option[0])) {
            case 'n': app->sort_key = SORT_NAME;  break;
            case 's': app->sort_key = SORT_SIZE;  break;
            case 'd': app->sort_key = SORT_DATE;  break;
            case 't': app->sort_key = SORT_TYPE;  break;
            case 'r': app->sort_desc = !app->sort_desc;       break;
            case 'h': app->show_hidden = !app->show_hidden;   break;
            default:  fm_warn("Unknown option '%s'.", option); break;
        }
    }
}

/* ===========================================================================
 *  12. FEATURE 2 - CHANGE DIRECTORY
 * =========================================================================== */
static void fm_action_chdir(AppState *app)
{
    char typed[FM_INPUT_MAX], target[FM_PATH_MAX];
    const char *home;
    int err;

    fm_title("CHANGE DIRECTORY");
    printf(" Current folder: %s\n", app->cwd);
    printf(" Type a path  (..  = parent folder,  ~  = home folder)\n");
    if (!fm_ask_path(" New folder (Enter = cancel): ", typed, sizeof typed)) return;

    if (typed[0] == '~' && (typed[1] == '\0' || FM_IS_SEP(typed[1]))) {
#ifdef _WIN32
        home = getenv("USERPROFILE");
#else
        home = getenv("HOME");
#endif
        if (home == NULL) {
            fm_error("The home folder is not known on this system.");
            return;
        }
        snprintf(target, sizeof target, "%s%s", home, typed + 1);
    } else {
        snprintf(target, sizeof target, "%s", typed);
    }

    if (!fm_path_exists(target)) {
        fm_error("The folder '%s' does not exist.", typed);
    } else if (!fm_is_dir(target)) {
        fm_error("'%s' is a file, not a folder.", typed);
    } else if (fm_chdir(target) != 0) {
        err = errno;
        fm_error("Cannot open '%s': %s", typed, strerror(err));
    } else {
        fm_refresh_cwd(app);
        fm_ok("Current folder is now: %s", app->cwd);
    }
}

/* ===========================================================================
 *  13. FEATURE 3 - CREATE FILE
 * =========================================================================== */

static void fm_textbuf_init(TextBuf *tb)
{
    tb->data = NULL;
    tb->len = 0;
    tb->cap = 0;
    tb->lines = 0;
}

static void fm_textbuf_free(TextBuf *tb)
{
    free(tb->data);
    fm_textbuf_init(tb);
}

/* Appends n characters to the buffer, growing it when needed. 0 = success. */
static int fm_textbuf_append(TextBuf *tb, const char *text, size_t n)
{
    if (tb->len + n + 1 > tb->cap) {
        size_t new_cap = (tb->cap == 0) ? 256 : tb->cap;
        char *bigger;
        while (new_cap < tb->len + n + 1) new_cap *= 2;
        bigger = (char *)realloc(tb->data, new_cap);
        if (bigger == NULL) return -1;
        tb->data = bigger;
        tb->cap = new_cap;
    }
    memcpy(tb->data + tb->len, text, n);
    tb->len += n;
    tb->data[tb->len] = '\0';
    return 0;
}

/*
 * Reads the text typed by the user line by line.
 * A line containing only :save finishes the input, :cancel discards it.
 * Returns 1 = save, 0 = cancel / input ended, -1 = out of memory.
 */
static int fm_read_content(TextBuf *tb)
{
    char chunk[FM_INPUT_MAX], command[FM_INPUT_MAX];
    int at_line_start = 1;
    size_t len;
    int complete;

    for (;;) {
        if (fgets(chunk, sizeof chunk, stdin) == NULL) return 0;
        len = strlen(chunk);
        complete = (len > 0 && chunk[len - 1] == '\n');
        if (!g_stdin_tty) {
            printf("%s", chunk);
            if (!complete) putchar('\n');
        }

        if (at_line_start && complete) {
            snprintf(command, sizeof command, "%s", chunk);
            fm_trim(command);
            if (strcmp(command, ":save") == 0)   return 1;
            if (strcmp(command, ":cancel") == 0) return 0;
        }
        if (fm_textbuf_append(tb, chunk, len) != 0) return -1;
        if (complete) {
            tb->lines++;
            at_line_start = 1;
        } else {
            at_line_start = 0;
        }
    }
}

static void fm_action_create_file(AppState *app)
{
    char name[FM_INPUT_MAX], reply[FM_INPUT_MAX];
    const char *mode = "w";
    struct stat st;
    TextBuf tb;
    FILE *fp;
    int result, err, chosen = 0;
    long long final_size = 0;
    (void)app;

    fm_title("CREATE FILE");
    if (!fm_ask_path(" New file name (Enter = cancel): ", name, sizeof name)) return;

    if (!fm_valid_name(fm_basename(name))) {
        fm_error("'%s' is not a valid file name.", name);
        fm_info("Names cannot be empty and cannot contain  < > \" | ? *  or control characters.");
        return;
    }
    if (fm_lstat(name, &st) == 0) {
        if (S_ISDIR(st.st_mode)) {
            fm_error("'%s' is a folder, so a file with this name cannot be created.", name);
            return;
        }
        if (!S_ISREG(st.st_mode)) {
            fm_error("'%s' already exists and is not a regular file (link, device or pipe).", name);
            return;
        }
        fm_warn("'%s' already exists (%lld bytes).", name, (long long)st.st_size);
        while (!chosen) {
            if (!fm_prompt(" Choose:  [O]verwrite   [A]ppend   [C]ancel : ", reply,
                           sizeof reply)) {
                return;
            }
            switch (tolower((unsigned char)reply[0])) {
                case 'o': mode = "w"; chosen = 1; break;
                case 'a': mode = "a"; chosen = 1; break;
                case 'c':
                case '\0': fm_info("Cancelled - the existing file was not touched."); return;
                default:  fm_warn("Please type O, A or C.");
            }
        }
    }

    printf("\n Type the content of the file, one line at a time.\n");
    printf(" Finish with a line containing only  :save   (or  :cancel  to discard).\n");
    fm_rule('-');
    fm_textbuf_init(&tb);
    result = fm_read_content(&tb);
    fm_rule('-');

    if (result < 0) {
        fm_error("Out of memory while reading the text.");
    } else if (result == 0) {
        fm_info("Cancelled - no file was written.");
    } else {
        fp = fopen(name, mode);
        if (fp == NULL) {
            err = errno;
            fm_error("Cannot create '%s': %s", name, strerror(err));
        } else {
            if (tb.len > 0 && fwrite(tb.data, 1, tb.len, fp) != tb.len) {
                fm_error("Writing to '%s' failed.", name);
                fclose(fp);
            } else if (fclose(fp) != 0) {
                fm_error("Could not finish writing '%s'.", name);
            } else {
                if (stat(name, &st) == 0) final_size = (long long)st.st_size;
                fm_ok("File '%s' %s: %ld line(s) %s, size is now %lld bytes.", name,
                      (mode[0] == 'a') ? "updated" : "saved", tb.lines,
                      (mode[0] == 'a') ? "appended" : "written", final_size);
            }
        }
    }
    fm_textbuf_free(&tb);
}

/* ===========================================================================
 *  14. FEATURE 4 - CREATE FOLDER
 * =========================================================================== */
static void fm_action_mkdir(AppState *app)
{
    char name[FM_INPUT_MAX];
    int err;
    (void)app;

    fm_title("CREATE FOLDER");
    if (!fm_ask_path(" New folder name (Enter = cancel): ", name, sizeof name)) return;
    fm_strip_trailing_sep(name);

    if (!fm_valid_name(fm_basename(name))) {
        fm_error("'%s' is not a valid folder name.", name);
        fm_info("Names cannot be empty and cannot contain  < > \" | ? *  or control characters.");
    } else if (fm_path_exists(name)) {
        fm_error("'%s' already exists.", name);
    } else if (fm_mkdir(name) != 0) {
        err = errno;
        fm_error("Cannot create folder '%s': %s", name, strerror(err));
        if (err == ENOENT) fm_info("The parent folder does not exist. Create it first.");
    } else {
        fm_ok("Folder '%s' created.", name);
    }
}

/* ===========================================================================
 *  15. FEATURE 5 - VIEW FILE
 * =========================================================================== */

/* Looks at the first bytes of the file; 1 = binary data, 0 = readable text. */
static int fm_looks_binary(FILE *fp)
{
    unsigned char buf[512];
    size_t n, i, odd = 0;

    n = fread(buf, 1, sizeof buf, fp);
    rewind(fp);
    for (i = 0; i < n; i++) {
        if (buf[i] == 0) return 1;                     /* a zero byte never occurs in text */
        if (buf[i] < 32 && buf[i] != 8 && buf[i] != 9 && buf[i] != 10 &&
            buf[i] != 12 && buf[i] != 13 && buf[i] != 27) odd++;
    }
    return n > 0 && odd * 20 > n;              /* more than 5 % odd control bytes */
}

/* Prints up to 'limit' bytes as a hexadecimal dump with an ASCII column. */
static void fm_hex_dump(FILE *fp, size_t limit)
{
    unsigned char buf[16];
    size_t offset = 0, n, i, want;

    while (offset < limit) {
        want = (limit - offset < sizeof buf) ? limit - offset : sizeof buf;
        n = fread(buf, 1, want, fp);
        if (n == 0) break;
        printf(" %08lX  ", (unsigned long)offset);
        for (i = 0; i < sizeof buf; i++) {
            if (i < n) printf("%02X ", buf[i]);
            else       printf("   ");
            if (i == 7) putchar(' ');
        }
        printf(" |");
        for (i = 0; i < n; i++) putchar(isprint(buf[i]) ? buf[i] : '.');
        printf("|\n");
        offset += n;
    }
}

static void fm_action_view(AppState *app)
{
    char name[FM_INPUT_MAX], reply[FM_INPUT_MAX], size_text[64];
    struct stat st;
    FILE *fp;
    int c, next, peek, line_no = 0, on_page = 0, at_start = 1, stopped = 0;
    (void)app;

    fm_title("VIEW FILE");
    if (!fm_ask_path(" File to view (Enter = cancel): ", name, sizeof name)) return;

    if (stat(name, &st) != 0) {
        fm_error("Cannot find '%s': %s", name, strerror(errno));
        return;
    }
    if (S_ISDIR(st.st_mode)) {
        fm_error("'%s' is a folder. Use option 1 or 11 to see what is inside it.", name);
        return;
    }
    if (!S_ISREG(st.st_mode)) {
        fm_error("'%s' is not a regular file (it is a device, pipe or socket).", name);
        return;
    }
    fp = fopen(name, "rb");
    if (fp == NULL) {
        fm_error("Cannot open '%s': %s", name, strerror(errno));
        return;
    }

    fm_size_detail((long long)st.st_size, size_text, sizeof size_text);
    printf("\n File: %s%s%s   Size: %s\n", fm_col(CLR_BOLD), name, fm_col(CLR_RESET), size_text);
    fm_rule('-');

    if (st.st_size == 0) {
        printf(" (the file is empty)\n");
    } else if (fm_looks_binary(fp)) {
        fm_info("Binary file - showing a hexadecimal preview of the first 256 bytes.");
        fm_hex_dump(fp, 256);
    } else {
        while ((c = fgetc(fp)) != EOF) {
            if (at_start) {
                printf(" %4d | ", ++line_no);
                at_start = 0;
            }
            if (c == '\r') {                               /* treat CR+LF as one line break */
                next = fgetc(fp);
                if (next == '\n') c = '\n';
                else if (next != EOF) ungetc(next, fp);
            }
            if (c != '\n' && c != '\t' && (c < 32 || c == 127)) c = '.';   /* keep terminal safe */
            putchar(c);
            if (c == '\n') {
                at_start = 1;
                if (++on_page >= FM_PAGE_LINES) {
                    peek = fgetc(fp);
                    if (peek == EOF) break;
                    ungetc(peek, fp);
                    printf("%s -- more -- press Enter for the next page, or q + Enter to stop : %s",
                           fm_col(CLR_DIM), fm_col(CLR_RESET));
                    fflush(stdout);
                    if (!fm_read_line(reply, sizeof reply) ||
                        tolower((unsigned char)reply[0]) == 'q') {
                        stopped = 1;
                        break;
                    }
                    on_page = 0;
                }
            }
        }
        if (!at_start) putchar('\n');                      /* last line had no line break */
        fm_rule('-');
        if (stopped) fm_info("Stopped after line %d.", line_no);
        else         fm_info("End of file - %d line(s) displayed.", line_no);
    }
    fclose(fp);
}

/* ===========================================================================
 *  16. FEATURE 6 - COPY FILE
 * =========================================================================== */

/*
 * Copies the bytes of src into dst using a 64 KB buffer (binary safe).
 * On failure the half-written dst is deleted, so callers pass a TEMPORARY file
 * (see fm_copy_safely). Returns 0 on success, -1 on failure (errno tells why).
 */
static int fm_copy_data(const char *src, const char *dst, long long *copied)
{
    FILE *in, *out;
    unsigned char *buffer;
    size_t n;
    long long total = 0;
    int failed = 0, saved;

    in = fopen(src, "rb");
    if (in == NULL) return -1;
    out = fopen(dst, "wb");
    if (out == NULL) {
        saved = errno;
        fclose(in);
        errno = saved;
        return -1;
    }
    buffer = (unsigned char *)malloc(FM_COPY_BUF);
    if (buffer == NULL) {
        fclose(in);
        fclose(out);
        remove(dst);
        errno = ENOMEM;
        return -1;
    }

    while ((n = fread(buffer, 1, FM_COPY_BUF, in)) > 0) {
        if (fwrite(buffer, 1, n, out) != n) {
            failed = 1;
            break;
        }
        total += (long long)n;
    }
    if (ferror(in)) failed = 1;
    if (!failed && fflush(out) != 0) failed = 1;
    saved = errno;
    if (fclose(out) != 0) failed = 1;
    fclose(in);
    free(buffer);

    if (failed) {
        if (saved == 0) saved = EIO;
        remove(dst);
        errno = saved;
        return -1;
    }
    *copied = total;
    return 0;
}

/*
 * Copies src to dst without ever damaging an existing dst: the data is written
 * to "dst.fm_part" first and renamed to dst only when the copy is complete.
 * 'mode' = permission bits for the new file (ignored on Windows).
 */
static int fm_copy_safely(const char *src, const char *dst, unsigned int mode, long long *copied)
{
    char part[FM_PATH_MAX];
    int n, saved;

    n = snprintf(part, sizeof part, "%s.fm_part", dst);
    if (n < 0 || (size_t)n >= sizeof part) {
        errno = ENAMETOOLONG;
        return -1;
    }
    if (fm_path_exists(part)) {                          /* never touch an unknown file */
        errno = EEXIST;
        return -1;
    }
    if (fm_copy_data(src, part, copied) != 0) return -1;
#ifdef _WIN32
    (void)mode;
    if (fm_path_exists(dst)) fm_remove_file(dst);        /* Windows rename() cannot replace */
#else
    chmod(part, mode & 07777u);                          /* keep the original permissions */
#endif
    if (rename(part, dst) != 0) {
        saved = errno;
        remove(part);
        errno = saved;
        return -1;
    }
    return 0;
}

static void fm_action_copy(AppState *app)
{
    char src[FM_INPUT_MAX], typed[FM_INPUT_MAX], dest[FM_PATH_MAX];
    char size_text[64], question[FM_PATH_MAX + 64];
    struct stat st_src, st_dst;
    long long copied = 0;
    clock_t started;
    double seconds;
    int kind, err;
    (void)app;

    fm_title("COPY FILE");
    if (!fm_ask_path(" Source file (Enter = cancel)      : ", src, sizeof src)) return;
    fm_strip_trailing_sep(src);

    if (stat(src, &st_src) != 0) {
        fm_error("Cannot find '%s': %s", src, strerror(errno));
        return;
    }
    if (S_ISDIR(st_src.st_mode)) {
        fm_error("'%s' is a folder. This option copies files only.", src);
        return;
    }
    if (!S_ISREG(st_src.st_mode)) {
        fm_error("'%s' is not a regular file.", src);
        return;
    }
    if (!fm_ask_path(" Destination (name or folder)      : ", typed, sizeof typed)) return;

    kind = fm_resolve_destination(src, typed, dest, sizeof dest);
    if (kind < 0) {
        fm_error("The destination folder '%s' does not exist.", typed);
        return;
    }
    if (kind == 1 && !fm_valid_name(fm_basename(dest))) {
        fm_error("'%s' is not a valid file name.", fm_basename(dest));
        return;
    }
    if (fm_same_file(src, dest)) {
        fm_error("The source and the destination are the same file.");
        return;
    }
    if (fm_lstat(dest, &st_dst) == 0) {
        if (S_ISDIR(st_dst.st_mode)) {
            fm_error("'%s' is a folder, so a file cannot be copied onto it.", dest);
            return;
        }
        if (!S_ISREG(st_dst.st_mode)) {
            fm_error("'%s' is not a regular file (link, device or pipe) and will not be "
                     "overwritten.", dest);
            return;
        }
        snprintf(question, sizeof question, "'%s' already exists. Overwrite it?", dest);
        if (!fm_confirm(question, 0)) {
            fm_info("Copy cancelled - the existing file was kept.");
            return;
        }
    }

    started = clock();
    if (fm_copy_safely(src, dest, (unsigned int)st_src.st_mode, &copied) != 0) {
        err = errno;
        fm_error("Copy failed: %s", strerror(err));
        if (err == EEXIST) {
            fm_info("A leftover file named '%s.fm_part' is in the way - "
                    "delete it and try again.", dest);
        } else if (fm_path_exists(dest)) {
            fm_info("The existing file '%s' was not changed.", dest);
        }
        return;
    }
    seconds = (double)(clock() - started) / (double)CLOCKS_PER_SEC;
    fm_size_detail(copied, size_text, sizeof size_text);
    fm_ok("Copied '%s' to '%s'", src, dest);
    fm_info("%s copied in %.2f seconds.", size_text, seconds);
}

/* ===========================================================================
 *  17. FEATURE 7 - MOVE / RENAME
 * =========================================================================== */
static void fm_action_move(AppState *app)
{
    char src[FM_INPUT_MAX], typed[FM_INPUT_MAX], dest[FM_PATH_MAX], question[FM_PATH_MAX + 64];
    struct stat st_src, st_dst;
    long long copied = 0;
    int kind, err, identical;
    const char *verb;
    (void)app;

    fm_title("MOVE / RENAME");
    if (!fm_ask_path(" Current name or path (Enter = cancel) : ", src, sizeof src)) return;
    fm_strip_trailing_sep(src);

    if (fm_lstat(src, &st_src) != 0) {
        fm_error("Cannot find '%s': %s", src, strerror(errno));
        return;
    }
    if (!fm_ask_path(" New name, or folder to move into      : ", typed, sizeof typed)) return;

    kind = fm_resolve_destination(src, typed, dest, sizeof dest);
    if (kind < 0) {
        fm_error("The destination folder '%s' does not exist.", typed);
        return;
    }
    if (kind == 1 && !fm_valid_name(fm_basename(dest))) {
        fm_error("'%s' is not a valid name.", fm_basename(dest));
        return;
    }

    identical = fm_same_file(src, dest);
#ifdef _WIN32
    /* Windows names are not case sensitive: a change of letter case is a real rename */
    if (identical && strcmp(fm_basename(src), fm_basename(dest)) == 0) {
#else
    if (identical) {
#endif
        fm_info("Nothing to do - the new name points to the same item.");
        return;
    }
    if (!identical && fm_lstat(dest, &st_dst) == 0) {
        if (S_ISDIR(st_dst.st_mode) || S_ISDIR(st_src.st_mode) || !S_ISREG(st_dst.st_mode)) {
            fm_error("'%s' already exists. Please choose another name.", dest);
            return;
        }
        snprintf(question, sizeof question, "'%s' already exists. Replace it?", dest);
        if (!fm_confirm(question, 0)) {
            fm_info("Cancelled - nothing was changed.");
            return;
        }
#ifdef _WIN32
        if (fm_remove_file(dest) != 0) {               /* Windows rename() cannot overwrite */
            fm_error("Cannot replace '%s': %s", dest, strerror(errno));
            return;
        }
#endif
    }

    verb = fm_same_parent(src, dest) ? "Renamed" : "Moved";
    if (rename(src, dest) == 0) {
        fm_ok("%s '%s' -> '%s'", verb, src, dest);
        return;
    }
    err = errno;
    if (err == EXDEV && S_ISREG(st_src.st_mode)) {      /* different disk: copy, then delete */
        fm_info("The destination is on another drive - copying, then deleting the original.");
        if (fm_copy_safely(src, dest, (unsigned int)st_src.st_mode, &copied) == 0 &&
            fm_remove_file(src) == 0) {
            fm_ok("Moved '%s' -> '%s' (%lld bytes)", src, dest, copied);
        } else {
            fm_error("Move failed: %s", strerror(errno));
        }
    } else if (err == EINVAL) {
        fm_error("Cannot move a folder into itself.");
    } else {
        fm_error("Cannot move '%s': %s", src, strerror(err));
    }
}

/* ===========================================================================
 *  18. FEATURE 8 - DELETE FILE / FOLDER
 * =========================================================================== */
static void fm_action_delete(AppState *app)
{
    char name[FM_INPUT_MAX], full[FM_PATH_MAX], answer[FM_INPUT_MAX], question[FM_PATH_MAX + 64];
    char size_text[64];
    struct stat st;
    TreeStats totals;
    long files = 0, dirs = 0;
    size_t plen;
    int err;

    fm_title("DELETE FILE / FOLDER");
    printf(" %sWarning:%s deleted items do NOT go to the Recycle Bin.\n",
           fm_col(CLR_YELLOW), fm_col(CLR_RESET));
    if (!fm_ask_path(" Name of the file or folder to delete (Enter = cancel): ", name,
                     sizeof name)) {
        return;
    }
    fm_strip_trailing_sep(name);

    if (fm_is_dot_name(name) || strcmp(fm_basename(name), "..") == 0) {
        fm_error("The special folders '.' and '..' cannot be deleted.");
        return;
    }
    if (fm_lstat(name, &st) != 0) {
        fm_error("Cannot find '%s': %s", name, strerror(errno));
        return;
    }

    if (!S_ISDIR(st.st_mode)) {                         /* ---- a file (or link) ---- */
        const char *kind = "file";
#ifdef S_ISLNK
        if (S_ISLNK(st.st_mode)) kind = "link";         /* the link is removed, not its target */
#endif
        fm_human_size((long long)st.st_size, size_text, sizeof size_text);
        snprintf(question, sizeof question, "Delete the %s '%s' (%s)?", kind, name,
                 size_text);
        if (!fm_confirm(question, 0)) {
            fm_info("Cancelled - '%s' was kept.", name);
        } else if (fm_remove_file(name) != 0) {
            err = errno;
            fm_error("Cannot delete '%s': %s", name, strerror(err));
        } else {
            fm_ok("%s '%s' deleted.", (kind[0] == 'l') ? "Link" : "File", name);
        }
        return;
    }

    /* ---- a folder: protect the current folder, its parents and the root ---- */
    if (fm_full_path(name, full, sizeof full)) {
        plen = strlen(full);
        if (fm_same_file(name, ".") ||
            (strncmp(app->cwd, full, plen) == 0 && FM_IS_SEP(app->cwd[plen])) ||
            (plen == 1 && FM_IS_SEP(full[0])) ||
            (plen == 3 && full[1] == ':' && FM_IS_SEP(full[2]))) {
            fm_error("Refusing to delete the current folder, one of its parents or a drive root.");
            return;
        }
    }

    memset(&totals, 0, sizeof totals);
    fm_scan_tree(name, 0, &totals);
    if (totals.files == 0 && totals.dirs == 0) {
        snprintf(question, sizeof question, "Delete the empty folder '%s'?", name);
        if (!fm_confirm(question, 0)) {
            fm_info("Cancelled - '%s' was kept.", name);
        } else if (fm_rmdir(name) != 0) {
            err = errno;
            fm_error("Cannot delete folder '%s': %s", name, strerror(err));
        } else {
            fm_ok("Folder '%s' deleted.", name);
        }
        return;
    }

    fm_human_size(totals.bytes, size_text, sizeof size_text);
    fm_warn("The folder '%s' is NOT empty.", name);
    printf("          It contains %ld file(s) and %ld sub-folder(s), %s in total.\n",
           totals.files, totals.dirs, size_text);
    if (!fm_prompt(" Type YES (capital letters) to delete everything inside it: ", answer,
                   sizeof answer) || strcmp(answer, "YES") != 0) {
        fm_info("Cancelled - '%s' was kept.", name);
        return;
    }
    if (fm_delete_tree(name, 0, &files, &dirs) != 0) {
        err = errno;
        fm_error("Deletion stopped: %s (removed %ld file(s), %ld folder(s) before the error).",
                 strerror(err), files, dirs);
    } else {
        fm_ok("Folder '%s' deleted (%ld file(s) and %ld sub-folder(s) removed).", name, files,
              dirs - 1);
    }
}

/* ===========================================================================
 *  19. FEATURE 9 - SEARCH FILES BY NAME
 * =========================================================================== */

/* Searches 'dir' (and below) in sorted order and prints every match. */
static void fm_search_dir(const char *dir, const char *rel, int depth, SearchCtx *ctx)
{
    DirList list;
    const FileEntry *e;
    char child[FM_PATH_MAX], child_rel[FM_PATH_MAX], size_text[64];
    int i, hit;

    fm_dirlist_init(&list);
    if (fm_load_directory(dir, &list, ctx->show_hidden) != 0) {
        fm_dirlist_free(&list);
        return;                                          /* unreadable folder: skip */
    }
    fm_sort_list(&list, SORT_NAME, 0);
    ctx->folders_scanned++;

    for (i = 0; i < list.count; i++) {
        e = &list.items[i];
        ctx->items_scanned++;
        if (fm_join_path(child, sizeof child, dir, e->name) != 0) continue;
        if (rel[0] == '\0') snprintf(child_rel, sizeof child_rel, "%s", e->name);
        else if (fm_join_path(child_rel, sizeof child_rel, rel, e->name) != 0) continue;

        hit = ctx->use_wildcard ? fm_wildcard_match(ctx->pattern, e->name)
                                : fm_contains_ci(e->name, ctx->pattern);
        if (hit) {
            ctx->matches++;
            if (ctx->printed < FM_SHOW_HITS) {
                if (e->type == FM_TYPE_DIR) snprintf(size_text, sizeof size_text, "folder");
                else fm_human_size(e->size, size_text, sizeof size_text);
                printf(" %4ld  %s%-7s%s  %s  (%s)\n", ctx->matches, fm_col(fm_type_color(e->type)),
                       fm_type_label(e->type), fm_col(CLR_RESET), child_rel, size_text);
                ctx->printed++;
            }
        }
        if (e->type == FM_TYPE_DIR && ctx->recursive && depth < FM_MAX_DEPTH) {
            fm_search_dir(child, child_rel, depth + 1, ctx);
        }
    }
    fm_dirlist_free(&list);
}

static void fm_action_search(AppState *app)
{
    char pattern[FM_INPUT_MAX], start[FM_INPUT_MAX];
    SearchCtx ctx;
    clock_t started;
    double seconds;

    fm_title("SEARCH FILES BY NAME");
    printf(" Type part of a name (example: report) or a wildcard (example: *.txt, data?.csv).\n");
    if (!fm_ask_path(" Search for (Enter = cancel)         : ", pattern, sizeof pattern)) return;

    if (!fm_prompt(" Start folder (Enter = current)      : ", start, sizeof start)) return;
    fm_strip_quotes(start);
    if (start[0] == '\0') snprintf(start, sizeof start, ".");
    if (!fm_is_dir(start)) {
        fm_error("'%s' is not a folder that can be searched.", start);
        return;
    }

    memset(&ctx, 0, sizeof ctx);
    ctx.pattern = pattern;
    ctx.use_wildcard = (strpbrk(pattern, "*?") != NULL);
    ctx.recursive = fm_confirm("Search inside sub-folders too?", 1);
    ctx.show_hidden = app->show_hidden || pattern[0] == '.';

    printf("\n Results (%s match, %s):\n", ctx.use_wildcard ? "wildcard" : "text",
           ctx.recursive ? "including sub-folders" : "this folder only");
    fm_rule('-');
    started = clock();
    fm_search_dir(start, "", 0, &ctx);
    seconds = (double)(clock() - started) / (double)CLOCKS_PER_SEC;
    if (ctx.matches == 0) printf(" (no matching names found)\n");
    fm_rule('-');

    if (ctx.matches > ctx.printed) {
        fm_warn("Only the first %ld of %ld matches are shown. Use a longer search text.",
                ctx.printed, ctx.matches);
    }
    if (ctx.matches == 0) fm_info("No match for '%s'.", pattern);
    else fm_ok("%ld match(es) found for '%s'.", ctx.matches, pattern);
    fm_info("Scanned %ld folder(s) and %ld item(s) in %.2f seconds.", ctx.folders_scanned,
            ctx.items_scanned, seconds);
}

/* ===========================================================================
 *  20. FEATURE 10 - DISPLAY FILE INFORMATION
 * =========================================================================== */

/* Counts lines, words and bytes of a text file. Returns 0 on success. */
static int fm_count_text(const char *path, long *lines, long *words, long long *bytes)
{
    FILE *fp = fopen(path, "rb");
    int c, in_word = 0, last = '\n';

    if (fp == NULL) return -1;
    *lines = 0;
    *words = 0;
    *bytes = 0;
    while ((c = fgetc(fp)) != EOF) {
        (*bytes)++;
        if (c == '\n') (*lines)++;
        if (isspace(c)) {
            in_word = 0;
        } else if (!in_word) {
            in_word = 1;
            (*words)++;
        }
        last = c;
    }
    if (last != '\n') (*lines)++;                        /* final line without line break */
    fclose(fp);
    return 0;
}

static void fm_action_info(AppState *app)
{
    char name[FM_INPUT_MAX], full[FM_PATH_MAX], parent[FM_PATH_MAX];
    char size_text[64], perms[48], when[32];
    struct stat st;
    TreeStats totals;
    const char *kind;
    FILE *fp;
    long lines, words;
    long long bytes;
    int binary;
    (void)app;

    fm_title("DISPLAY FILE INFORMATION");
    if (!fm_ask_path(" File or folder name (Enter = cancel): ", name, sizeof name)) return;
    fm_strip_trailing_sep(name);

    if (fm_lstat(name, &st) != 0) {
        fm_error("Cannot find '%s': %s", name, strerror(errno));
        return;
    }
    if (!fm_full_path(name, full, sizeof full)) snprintf(full, sizeof full, "%s", name);
    fm_parent_of(full, parent, sizeof parent);

    if (S_ISDIR(st.st_mode))      kind = "Folder (directory)";
    else if (S_ISREG(st.st_mode)) kind = "Regular file";
#ifdef S_ISLNK
    else if (S_ISLNK(st.st_mode)) kind = "Symbolic link";
#endif
    else                          kind = "Special file (device, pipe or socket)";

    fm_size_detail((long long)st.st_size, size_text, sizeof size_text);
    fm_perm_string((unsigned int)st.st_mode, perms, sizeof perms);

    printf("\n");
    printf(" %sName           :%s %s\n", fm_col(CLR_BOLD), fm_col(CLR_RESET), fm_basename(full));
    printf(" %sLocation       :%s %s\n", fm_col(CLR_BOLD), fm_col(CLR_RESET), parent);
    printf(" %sFull path      :%s %s\n", fm_col(CLR_BOLD), fm_col(CLR_RESET), full);
    printf(" %sType           :%s %s", fm_col(CLR_BOLD), fm_col(CLR_RESET), kind);
    if (S_ISREG(st.st_mode) && fm_extension(fm_basename(full))[0] != '\0') {
        printf("  (extension: .%s)", fm_extension(fm_basename(full)));
    }
    printf("\n");
    if (!S_ISDIR(st.st_mode)) {
        printf(" %sSize           :%s %s\n", fm_col(CLR_BOLD), fm_col(CLR_RESET), size_text);
    }
    printf(" %sPermissions    :%s %s\n", fm_col(CLR_BOLD), fm_col(CLR_RESET), perms);
    fm_format_time(st.st_mtime, 1, when, sizeof when);
    printf(" %sLast modified  :%s %s\n", fm_col(CLR_BOLD), fm_col(CLR_RESET), when);
    fm_format_time(st.st_atime, 1, when, sizeof when);
    printf(" %sLast accessed  :%s %s\n", fm_col(CLR_BOLD), fm_col(CLR_RESET), when);
    fm_format_time(st.st_ctime, 1, when, sizeof when);
#ifdef _WIN32
    printf(" %sCreated        :%s %s\n", fm_col(CLR_BOLD), fm_col(CLR_RESET), when);
#else
    printf(" %sStatus changed :%s %s\n", fm_col(CLR_BOLD), fm_col(CLR_RESET), when);
#endif

    if (S_ISDIR(st.st_mode)) {
        memset(&totals, 0, sizeof totals);
        fm_scan_tree(name, 0, &totals);
        fm_human_size(totals.bytes, size_text, sizeof size_text);
        printf(" %sContents       :%s %ld file(s) and %ld sub-folder(s), %s in total\n",
               fm_col(CLR_BOLD), fm_col(CLR_RESET), totals.files, totals.dirs, size_text);
    } else if (S_ISREG(st.st_mode)) {
        fp = fopen(name, "rb");
        if (fp == NULL) {
            printf(" %sContents       :%s cannot be read (%s)\n", fm_col(CLR_BOLD),
                   fm_col(CLR_RESET), strerror(errno));
        } else {
            binary = fm_looks_binary(fp);
            fclose(fp);
            if (binary) {
                printf(" %sContents       :%s binary data\n", fm_col(CLR_BOLD), fm_col(CLR_RESET));
            } else if ((long long)st.st_size > FM_COUNT_LIMIT) {
                printf(" %sContents       :%s text file (too large to count lines and words)\n",
                       fm_col(CLR_BOLD), fm_col(CLR_RESET));
            } else if (fm_count_text(name, &lines, &words, &bytes) == 0) {
                printf(" %sContents       :%s text - %ld line(s), %ld word(s), %lld character(s)\n",
                       fm_col(CLR_BOLD), fm_col(CLR_RESET), lines, words, bytes);
            }
        }
    }
}

/* ===========================================================================
 *  21. FEATURE 11 - DIRECTORY TREE VIEW  (extra feature, uses recursion)
 * =========================================================================== */
static void fm_tree_dir(const char *dir, const char *prefix, int depth, int max_depth,
                        int show_hidden, TreeStats *totals)
{
    DirList list;
    const FileEntry *e;
    char child[FM_PATH_MAX], next_prefix[256];
    int i, last;

    fm_dirlist_init(&list);
    if (fm_load_directory(dir, &list, show_hidden) != 0) {
        printf("%s`-- %s[cannot read this folder]%s\n", prefix, fm_col(CLR_RED), fm_col(CLR_RESET));
        fm_dirlist_free(&list);
        return;
    }
    fm_sort_list(&list, SORT_NAME, 0);

    for (i = 0; i < list.count; i++) {
        if (totals->files + totals->dirs >= FM_TREE_LIMIT) {
            totals->truncated = 1;                        /* stop: the output would be huge */
            break;
        }
        e = &list.items[i];
        last = (i == list.count - 1);
        printf("%s%s%s%s%s%s\n", prefix, last ? "`-- " : "|-- ", fm_col(fm_type_color(e->type)),
               e->name, (e->type == FM_TYPE_DIR) ? "/" : "", fm_col(CLR_RESET));
        if (e->type == FM_TYPE_DIR) {
            totals->dirs++;
            if (depth < max_depth && fm_join_path(child, sizeof child, dir, e->name) == 0 &&
                strlen(prefix) + 4 < sizeof next_prefix) {
                snprintf(next_prefix, sizeof next_prefix, "%s%s", prefix, last ? "    " : "|   ");
                fm_tree_dir(child, next_prefix, depth + 1, max_depth, show_hidden, totals);
                if (totals->truncated) break;
            }
        } else {
            totals->files++;
        }
    }
    fm_dirlist_free(&list);
}

static void fm_action_tree(AppState *app)
{
    char start[FM_INPUT_MAX], depth_text[FM_INPUT_MAX];
    TreeStats totals;
    long depth = 3;
    char *end;

    fm_title("DIRECTORY TREE VIEW");
    if (!fm_prompt(" Start folder (Enter = current)        : ", start, sizeof start)) return;
    fm_strip_quotes(start);
    if (start[0] == '\0') snprintf(start, sizeof start, ".");
    if (!fm_is_dir(start)) {
        fm_error("'%s' is not a folder.", start);
        return;
    }
    if (!fm_prompt(" Levels to show (1-10, Enter = 3)      : ", depth_text,
                   sizeof depth_text)) {
        return;
    }
    if (depth_text[0] != '\0') {
        depth = strtol(depth_text, &end, 10);
        if (*end != '\0' || depth < 1 || depth > 10) {
            fm_warn("'%s' is not a number from 1 to 10 - using 3 levels.", depth_text);
            depth = 3;
        }
    }

    memset(&totals, 0, sizeof totals);
    printf("\n %s%s%s\n", fm_col(CLR_BLUE), (strcmp(start, ".") == 0) ? app->cwd : start,
           fm_col(CLR_RESET));
    fm_tree_dir(start, "", 1, (int)depth, app->show_hidden, &totals);
    fm_rule('-');
    if (totals.truncated) {
        fm_warn("Output stopped after %d entries. Use fewer levels or a smaller start folder.",
                FM_TREE_LIMIT);
    }
    fm_info("%ld folder(s) and %ld file(s) shown (up to %ld level(s) deep).", totals.dirs,
            totals.files, depth);
}

/* ===========================================================================
 *  22. MAIN MENU
 * =========================================================================== */

static void fm_show_menu(const AppState *app)
{
    char where[FM_PATH_MAX];
    int i;

    fm_clear_screen();
    fm_rule('=');
    fm_center("FILE MANAGER SYSTEM USING C", CLR_BOLD);
    fm_center("24B15CS111 - Software Development Fundamentals Lab-1", CLR_DIM);
    fm_rule('=');
    fm_shorten_left(app->cwd, where, sizeof where, FM_WIDTH - 22);
    printf(" Current folder : %s%s%s\n", fm_col(CLR_BOLD), where, fm_col(CLR_RESET));
    if (strcmp(app->cwd, "(unknown)") == 0) {
        fm_warn("The current folder no longer exists. Use option 2 to go to another folder.");
    }
    printf(" Sort order     : %s (%s)    Hidden files: %s\n", fm_sort_label(app->sort_key),
           app->sort_desc ? "descending" : "ascending", app->show_hidden ? "shown" : "not shown");
    fm_rule('-');
    for (i = 0; i < MENU_COUNT; i++) printf("  %2d. %s\n", i + 1, MENU_ITEMS[i]);
    printf("   0. Exit\n");
    fm_rule('-');
}

static void fm_usage(const char *program)
{
    printf("File Manager System Using C\n\n");
    printf("Usage: %s [options] [start_folder]\n\n", program);
    printf("Options:\n");
    printf("  --color      always use colours\n");
    printf("  --no-color   never use colours\n");
    printf("  --no-clear   do not clear the screen before the menu\n");
    printf("  --help       show this help\n");
}

int main(int argc, char *argv[])
{
    AppState app;
    char line[FM_INPUT_MAX];
    const char *start_folder = NULL;
    int color_mode = -1;                 /* -1 = automatic, 0 = off, 1 = on */
    int allow_clear = 1;
    long choice;
    char *end;
    int i;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            fm_usage(argv[0]);
            return 0;
        } else if (strcmp(argv[i], "--no-color") == 0) {
            color_mode = 0;
        } else if (strcmp(argv[i], "--color") == 0) {
            color_mode = 1;
        } else if (strcmp(argv[i], "--no-clear") == 0) {
            allow_clear = 0;
        } else if (argv[i][0] == '-') {
            fprintf(stderr, "Unknown option '%s'. Try --help.\n", argv[i]);
            return 2;
        } else {
            start_folder = argv[i];
        }
    }

    if (color_mode == 1) {
        fm_enable_colors();                              /* switch on ANSI support if needed */
        g_color = 1;
    } else if (color_mode == -1) {
        g_color = fm_stdout_is_tty() && getenv("NO_COLOR") == NULL && fm_enable_colors();
    }
    g_clear = allow_clear && fm_stdout_is_tty();
    g_stdin_tty = fm_stdin_is_tty();

    if (start_folder != NULL && fm_chdir(start_folder) != 0) {
        fm_error("Cannot open the start folder '%s': %s", start_folder, strerror(errno));
        return 1;
    }

    memset(&app, 0, sizeof app);
    app.sort_key = SORT_NAME;
    fm_refresh_cwd(&app);

    for (;;) {
        fm_refresh_cwd(&app);                            /* the folder may have changed outside */
        fm_show_menu(&app);
        if (!fm_prompt(" Enter your choice (0-11): ", line, sizeof line)) {
            printf("\n");
            fm_info("Input closed - leaving the File Manager.");
            break;
        }
        if (line[0] == '\0') continue;                   /* just show the menu again */

        choice = strtol(line, &end, 10);
        if (*end != '\0' || choice < 0 || choice > MENU_COUNT) {
            fm_error("'%s' is not a valid choice. Please type a number from 0 to %d.", line,
                     MENU_COUNT);
            fm_pause();
            continue;
        }
        if (choice == 0) {
            printf("\n");
            fm_ok("Thank you for using the File Manager. Goodbye!");
            break;
        }

        switch (choice) {
            case 1:  fm_action_list(&app);         break;
            case 2:  fm_action_chdir(&app);        break;
            case 3:  fm_action_create_file(&app);  break;
            case 4:  fm_action_mkdir(&app);        break;
            case 5:  fm_action_view(&app);         break;
            case 6:  fm_action_copy(&app);         break;
            case 7:  fm_action_move(&app);         break;
            case 8:  fm_action_delete(&app);       break;
            case 9:  fm_action_search(&app);       break;
            case 10: fm_action_info(&app);         break;
            case 11: fm_action_tree(&app);         break;
            default: break;
        }
        fm_pause();
    }
    return 0;
}

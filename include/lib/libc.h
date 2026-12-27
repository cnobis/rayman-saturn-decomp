/* An early version of newlib. Its printf differs from the one in later versions.

   The library's state is in a single struct (libc_current_state). Functions with _state in their names take it as the
   first argument. */
#ifndef LIB_LIBC_H
#define LIB_LIBC_H

typedef unsigned int size_t;

typedef char *va_list;
#define va_start(ap, last) (ap = (va_list)__builtin_next_arg(last))
#define va_end(ap)

struct Reent;

/* newlib's FILE. Its field names are in parentheses */
typedef struct File {
    unsigned char *position;           /* (_p) */
    int read_left;                     /* (_r) */
    int write_left;                    /* (_w) */
    short flags;                       /* 0 marks a free struct (_flags) */
    short file;                        /* file descriptor, -1 for none (_file) */
    unsigned char *buffer;             /* (_bf._base) */
    int buffer_size;                   /* (_bf._size) */
    int line_buffer_size;              /* -buffer_size if line buffered, else 0 (_lbfsize) */
    void *cookie;                      /* argument of the callbacks, always the stream itself (_cookie) */
    int (*read)(void *cookie, char *buf, int n);
    int (*write)(void *cookie, const char *buf, int n);
    long (*seek)(void *cookie, long offset, int whence);
    int (*close)(void *cookie);
    unsigned char *pushed_back;        /* ungetc buffer (_ub._base) */
    int pushed_back_size;
    unsigned char *saved_position;     /* position and read_left before the ungetc (_up, _ur) */
    int saved_read_left;
    unsigned char pushed_back_room[3]; /* enough for most ungetc calls (_ubuf) */
    unsigned char own_buffer[1];       /* for unbuffered streams (_nbuf) */
    unsigned char *line;               /* fgetline buffer (_lb._base) */
    int line_size;
    int block_size;
    long offset;                       /* file position (_offset) */
    struct Reent *state;               /* (_data) */
} File;

/* newlib's __SLBF, __SNBF and so on, in the same order */
#define STREAM_BY_LINES 0x0001     /* line buffered */
#define STREAM_UNBUFFERED 0x0002
#define STREAM_READING 0x0004
#define STREAM_WRITING 0x0008
#define STREAM_READ_WRITE 0x0010
#define STREAM_AT_END 0x0020
#define STREAM_ERROR 0x0040
#define STREAM_HEAP_BUFFER 0x0080
#define STREAM_APPENDS 0x0100      /* seeks to the end before each write */
#define STREAM_TO_STRING 0x0200    /* sprintf */
#define STREAM_SEEKS_BLOCKS 0x0400 /* may seek within the buffer */
#define STREAM_SEEKS_PLAIN 0x0800  /* may not */
#define STREAM_OFFSET_KNOWN 0x1000

#define EOF (-1)

#define BUFSIZ 1024

/* newlib's struct _glue */
typedef struct StreamBlock {
    struct StreamBlock *next;
    int count;
    File *streams;
} StreamBlock;

/* newlib's struct _atexit. Nothing registers a function. */
typedef struct Atexit {
    struct Atexit *next;
    char unk_4[132];
} Atexit;

/* Header in front of each malloc block. next links the free ones. */
typedef union BlockHead {
    union BlockHead *next;
    struct {
        unsigned char mark; /* BLOCK_IN_USE */
        char size_class;    /* 8 << size_class bytes with the header */
    } used;
} BlockHead;

#define BLOCK_SIZES 30

/* newlib's struct _reent */
typedef struct Reent {
    int errno_;
    File *in;                             /* stdin, stdout and stderr */
    File *out;
    File *err;
    char unk_10[32];
    long random;
    char unk_34[40];
    int streams_ready;
    void (*cleanup)(struct Reent *state); /* flushes all streams at exit. Never called */
    struct Bigint *digits;                /* last result of double_to_digits (freed by the next call) */
    int digits_size_class;
    struct Bigint *powers_of_five;        /* 5 to the 4, 8, 16 and so on (computed as needed) */
    struct Bigint **free_bigints;         /* free lists by size class (see also ALL_BIGINTS) */
    char unk_74[4];
    int text_buffer_size;                 /* for libc_ecvt_digits and libc_fcvt_digits */
    char *text_buffer;
    BlockHead *free_blocks[BLOCK_SIZES];  /* free lists by size class */
    int blocks_in_use[BLOCK_SIZES];
    Atexit *atexit;
    Atexit first_atexit;
    StreamBlock streams;                  /* the first block is standard_streams */
    File standard_streams[3];
    char unk_310[4];
} Reent;

struct stat {
    short st_dev;
    unsigned short st_ino;
    unsigned long st_mode;
    char unk_8[52];
};

/* File type in st_mode */
#define S_IFMT 0170000
#define S_IFCHR 0020000 /* character device */
#define S_IFREG 0100000 /* regular file */

/* newlib's __siov and __suio (a list of buffers to write) */
struct siov {
    const void *iov_base;
    size_t iov_len;
};

struct suio {
    struct siov *uio_iov;
    int uio_iovcnt;
    int uio_resid; /* bytes left in all of them */
};

/* Digits are written backwards from the end of a buffer of this size. */
#define PRINTF_BUFFER_SIZE 128

extern Reent *libc_current_state;

/* Always 0. system_trap is meant to store errors here but has a bug (see lib/libc/system_calls.c). */
extern int system_error_code;

/* newlib's CHECK_INIT */
#define STREAM_CHECK_STATE(fp)                \
    do {                                      \
        if ((fp)->state == 0)                 \
            (fp)->state = libc_current_state; \
        if (!(fp)->state->streams_ready)      \
            libc_streams_init((fp)->state);   \
    } while (0)

/* lib/libc/string_copy.c */
char *strcpy(char *dst, const char *src);
char *libc_strcat(char *dst, const char *src);

/* lib/libc/random.c */
int libc_rand(void);

/* lib/libc/strcmp.c */
int libc_strcmp(const char *s1, const char *s2);

/* lib/libc/memcpy.c */
void *memcpy(void *dst, const void *src, size_t len);

/* lib/libc/strlen.c */
size_t strlen(const char *str);

/* lib/libc/memset.c */
void *libc_memset(void *dst, int value, size_t len);

/* lib/libc/sprintf.c */
int libc_sprintf(char *str, const char *fmt, ...);

/* lib/libc/memmove.c */
void *libc_memmove(void *dst, const void *src, size_t len);

/* lib/libc/memcmp.c */
int libc_memcmp(const void *m1, const void *m2, size_t len);

/* lib/libc/string_counted.c */
int libc_strncmp(const char *s1, const char *s2, size_t count);
char *libc_strncpy(char *dst, const char *src, size_t count);

/* lib/libc/printf.c */
int libc_vfprintf(File *fp, const char *fmt, va_list ap);

/* lib/libc/malloc.c */
void *libc_malloc_state(Reent *state, size_t size);
void libc_free_block(Reent *state, void *memory);
void *libc_realloc_state(Reent *state, void *memory, size_t size);

/* lib/libc/streams.c */
void libc_streams_flush(Reent *state);
void libc_streams_init(Reent *state);
int libc_fputs(const char *s, File *fp);
int libc_putc(int c, File *fp);

/* lib/libc/printf_digits.c */
char *printf_long_long_digits(char *buf, long long val, char fmt);
char *printf_long_digits(char *buf, long val, char fmt);
char *printf_short_digits(char *buf, short val, char fmt);

/* lib/libc/printf_double.c */
char *printf_double_text(Reent *state, char *buffer, double value, int precision, int width, char type, int point);

/* lib/libc/stream_io.c */
void *libc_sbrk_state(Reent *state, int increment);
int libc_fprintf(File *fp, const char *fmt, ...);
int libc_stream_read(void *cookie, char *buf, int n);
int libc_stream_write(void *cookie, const char *buf, int n);
long libc_stream_seek(void *cookie, long offset, int whence);
int libc_stream_close(void *cookie);
int libc_fflush(File *fp);
int libc_streams_walk(Reent *state, int (*function)(File *));

/* lib/libc/stream_write.c */
int libc_stream_write_buffers(File *fp, struct suio *list);
int libc_putc_flush(int c, File *fp);

/* lib/libc/system_calls.c */
int libc_close_state(Reent *state, int fd);
int libc_lseek_state(Reent *state, int fd, int pos, int whence);
int libc_read_state(Reent *state, int fd, void *buf, int count);
int libc_write_state(Reent *state, int fd, const void *buf, int count);
void *system_extend_heap(int increment);
int system_file_status(int fd, struct stat *st);
int system_is_terminal(int fd);
int system_exit(int status);
int system_kill(int pid, int sig);
int system_process_id(void);

/* lib/libc/printf_plain.c */
int libc_vfprintf_plain(File *fp, const char *fmt, va_list ap);

/* lib/libc/stream_prepare_write.c */
int libc_stream_prepare_write(File *fp);

/* lib/libc/memchr_and_calloc.c */
void *libc_memchr(const void *memory, int c, size_t len);
void *libc_calloc_state(Reent *state, size_t count, size_t size);

/* lib/libc/stream_buffer.c */
void libc_stream_make_buffer(File *fp);

/* lib/libc/signals.c */
int libc_raise(int sig);
int libc_fstat_state(Reent *state, int fd, struct stat *st);

#endif

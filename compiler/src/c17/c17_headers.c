/*
 * c17_headers.c — Standard headers bundled with Extended C mode.
 *
 * These are declarations only. Every function declared here is the real C
 * library implementation, resolved by the system linker (musl/glibc on Linux,
 * UCRT on Windows). Nothing here implements or simulates library behaviour.
 */
#include "c17.h"

#include <string.h>

static const char H_STDDEF[] =
    "#ifndef __CM_STDDEF_H\n#define __CM_STDDEF_H\n"
    "#ifdef _WIN32\ntypedef unsigned long long size_t;\ntypedef long long ptrdiff_t;\n"
    "#else\ntypedef unsigned long size_t;\ntypedef long ptrdiff_t;\n#endif\n"
    "typedef int wchar_t;\n"
    "#define NULL ((void *)0)\n"
    "#define offsetof(T, m) ((size_t)&(((T *)0)->m))\n"
    "#endif\n";

static const char H_STDBOOL[] =
    "#ifndef __CM_STDBOOL_H\n#define __CM_STDBOOL_H\n"
    "#define bool _Bool\n#define true 1\n#define false 0\n#define __bool_true_false_are_defined 1\n"
    "#endif\n";

static const char H_STDINT[] =
    "#ifndef __CM_STDINT_H\n#define __CM_STDINT_H\n"
    "typedef signed char int8_t;\ntypedef short int16_t;\ntypedef int int32_t;\ntypedef long long int64_t;\n"
    "typedef unsigned char uint8_t;\ntypedef unsigned short uint16_t;\ntypedef unsigned int uint32_t;\n"
    "typedef unsigned long long uint64_t;\n"
    "#ifdef _WIN32\ntypedef long long intptr_t;\ntypedef unsigned long long uintptr_t;\n"
    "#else\ntypedef long intptr_t;\ntypedef unsigned long uintptr_t;\n#endif\n"
    "typedef long long intmax_t;\ntypedef unsigned long long uintmax_t;\n"
    "#define INT8_MIN (-128)\n#define INT8_MAX 127\n#define UINT8_MAX 255\n"
    "#define INT16_MIN (-32767-1)\n#define INT16_MAX 32767\n#define UINT16_MAX 65535\n"
    "#define INT32_MIN (-2147483647-1)\n#define INT32_MAX 2147483647\n#define UINT32_MAX 4294967295U\n"
    "#define INT64_MIN (-9223372036854775807LL-1)\n#define INT64_MAX 9223372036854775807LL\n"
    "#define UINT64_MAX 18446744073709551615ULL\n"
    "#endif\n";

static const char H_LIMITS[] =
    "#ifndef __CM_LIMITS_H\n#define __CM_LIMITS_H\n"
    "#define CHAR_BIT 8\n#define SCHAR_MIN (-128)\n#define SCHAR_MAX 127\n#define UCHAR_MAX 255\n"
    "#define CHAR_MIN (-128)\n#define CHAR_MAX 127\n"
    "#define SHRT_MIN (-32768)\n#define SHRT_MAX 32767\n#define USHRT_MAX 65535\n"
    "#define INT_MIN (-2147483647-1)\n#define INT_MAX 2147483647\n#define UINT_MAX 4294967295U\n"
    "#ifdef _WIN32\n#define LONG_MIN (-2147483647L-1)\n#define LONG_MAX 2147483647L\n#define ULONG_MAX 4294967295UL\n"
    "#else\n#define LONG_MIN (-9223372036854775807L-1)\n#define LONG_MAX 9223372036854775807L\n"
    "#define ULONG_MAX 18446744073709551615UL\n#endif\n"
    "#define LLONG_MIN (-9223372036854775807LL-1)\n#define LLONG_MAX 9223372036854775807LL\n"
    "#define ULLONG_MAX 18446744073709551615ULL\n"
    "#endif\n";

static const char H_STDIO[] =
    "#ifndef __CM_STDIO_H\n#define __CM_STDIO_H\n#include <stddef.h>\n"
    "typedef struct __cm_FILE FILE;\n"
    "#define EOF (-1)\n#define BUFSIZ 8192\n#define SEEK_SET 0\n#define SEEK_CUR 1\n#define SEEK_END 2\n"
    "#ifdef _WIN32\nFILE *__acrt_iob_func(unsigned index);\n"
    "#define stdin (__acrt_iob_func(0))\n#define stdout (__acrt_iob_func(1))\n#define stderr (__acrt_iob_func(2))\n"
    "#else\nextern FILE *stdin;\nextern FILE *stdout;\nextern FILE *stderr;\n#endif\n"
    "int printf(const char *restrict format, ...);\n"
    "int fprintf(FILE *restrict stream, const char *restrict format, ...);\n"
    "int sprintf(char *restrict s, const char *restrict format, ...);\n"
    "int snprintf(char *restrict s, size_t n, const char *restrict format, ...);\n"
    "int scanf(const char *restrict format, ...);\n"
    "int fscanf(FILE *restrict stream, const char *restrict format, ...);\n"
    "int sscanf(const char *restrict s, const char *restrict format, ...);\n"
    "int getchar(void);\nint putchar(int c);\nint puts(const char *s);\n"
    "int fgetc(FILE *stream);\nint fputc(int c, FILE *stream);\nint getc(FILE *stream);\nint putc(int c, FILE *stream);\n"
    "int ungetc(int c, FILE *stream);\n"
    "char *fgets(char *restrict s, int n, FILE *restrict stream);\n"
    "int fputs(const char *restrict s, FILE *restrict stream);\n"
    "int fflush(FILE *stream);\nint feof(FILE *stream);\nint ferror(FILE *stream);\nvoid clearerr(FILE *stream);\n"
    "void perror(const char *s);\n"
    "size_t fread(void *restrict ptr, size_t size, size_t n, FILE *restrict stream);\n"
    "size_t fwrite(const void *restrict ptr, size_t size, size_t n, FILE *restrict stream);\n"
    "#endif\n";

static const char H_STDLIB[] =
    "#ifndef __CM_STDLIB_H\n#define __CM_STDLIB_H\n#include <stddef.h>\n"
    "#define EXIT_SUCCESS 0\n#define EXIT_FAILURE 1\n"
    "#ifdef _WIN32\n#define RAND_MAX 0x7fff\n#else\n#define RAND_MAX 0x7fffffff\n#endif\n"
    "void *malloc(size_t size);\nvoid *calloc(size_t n, size_t size);\nvoid *realloc(void *p, size_t size);\n"
    "void free(void *p);\n"
    "_Noreturn void exit(int status);\n_Noreturn void abort(void);\n"
    "int atoi(const char *s);\nlong atol(const char *s);\nlong long atoll(const char *s);\ndouble atof(const char *s);\n"
    "long strtol(const char *restrict s, char **restrict end, int base);\n"
    "unsigned long strtoul(const char *restrict s, char **restrict end, int base);\n"
    "long long strtoll(const char *restrict s, char **restrict end, int base);\n"
    "double strtod(const char *restrict s, char **restrict end);\n"
    "int rand(void);\nvoid srand(unsigned seed);\n"
    "int abs(int x);\nlong labs(long x);\nlong long llabs(long long x);\n"
    "void qsort(void *base, size_t n, size_t size, int (*cmp)(const void *, const void *));\n"
    "void *bsearch(const void *key, const void *base, size_t n, size_t size, int (*cmp)(const void *, const void *));\n"
    "char *getenv(const char *name);\n"
    "int atexit(void (*func)(void));\n_Noreturn void _Exit(int status);\n"
    "unsigned long long strtoull(const char *restrict s, char **restrict end, int base);\n"
    "float strtof(const char *restrict s, char **restrict end);\n"
    "#endif\n";

static const char H_STRING[] =
    "#ifndef __CM_STRING_H\n#define __CM_STRING_H\n#include <stddef.h>\n"
    "size_t strlen(const char *s);\n"
    "char *strcpy(char *restrict d, const char *restrict s);\n"
    "char *strncpy(char *restrict d, const char *restrict s, size_t n);\n"
    "char *strcat(char *restrict d, const char *restrict s);\n"
    "char *strncat(char *restrict d, const char *restrict s, size_t n);\n"
    "int strcmp(const char *a, const char *b);\nint strncmp(const char *a, const char *b, size_t n);\n"
    "char *strchr(const char *s, int c);\nchar *strrchr(const char *s, int c);\n"
    "char *strstr(const char *h, const char *n);\n"
    "char *strtok(char *restrict s, const char *restrict delim);\n"
    "size_t strspn(const char *s, const char *a);\nsize_t strcspn(const char *s, const char *r);\n"
    "char *strpbrk(const char *s, const char *a);\n"
    "void *memcpy(void *restrict d, const void *restrict s, size_t n);\n"
    "void *memmove(void *d, const void *s, size_t n);\n"
    "void *memset(void *d, int c, size_t n);\n"
    "int memcmp(const void *a, const void *b, size_t n);\n"
    "void *memchr(const void *s, int c, size_t n);\n"
    "char *strerror(int e);\n"
    "#endif\n";

static const char H_CTYPE[] =
    "#ifndef __CM_CTYPE_H\n#define __CM_CTYPE_H\n"
    "int isalnum(int c);\nint isalpha(int c);\nint isblank(int c);\nint iscntrl(int c);\nint isdigit(int c);\n"
    "int isgraph(int c);\nint islower(int c);\nint isprint(int c);\nint ispunct(int c);\nint isspace(int c);\n"
    "int isupper(int c);\nint isxdigit(int c);\nint tolower(int c);\nint toupper(int c);\n"
    "#endif\n";

static const char H_MATH[] =
    "#ifndef __CM_MATH_H\n#define __CM_MATH_H\n"
    "#define M_PI 3.14159265358979323846\n#define M_E 2.7182818284590452354\n"
    "#define HUGE_VAL (1e300 * 1e300)\n#define INFINITY (1e300f * 1e300f)\n#define NAN (0.0f / 0.0f)\n"
    "double sqrt(double x);\ndouble pow(double x, double y);\ndouble fabs(double x);\n"
    "double floor(double x);\ndouble ceil(double x);\ndouble round(double x);\ndouble trunc(double x);\n"
    "double fmod(double x, double y);\n"
    "double sin(double x);\ndouble cos(double x);\ndouble tan(double x);\n"
    "double asin(double x);\ndouble acos(double x);\ndouble atan(double x);\ndouble atan2(double y, double x);\n"
    "double exp(double x);\ndouble log(double x);\ndouble log10(double x);\ndouble log2(double x);\n"
    "double hypot(double x, double y);\ndouble cbrt(double x);\n"
    "float sqrtf(float x);\nfloat powf(float x, float y);\nfloat fabsf(float x);\n"
    "double sinh(double x);\ndouble cosh(double x);\ndouble tanh(double x);\n"
    "double fmin(double x, double y);\ndouble fmax(double x, double y);\n"
    "long lround(double x);\nlong long llround(double x);\ndouble modf(double x, double *ip);\n"
    "double frexp(double x, int *e);\ndouble ldexp(double x, int e);\ndouble exp2(double x);\n"
    "float floorf(float x);\nfloat ceilf(float x);\nfloat roundf(float x);\nfloat sinf(float x);\nfloat cosf(float x);\n"
    "/* classification macros evaluate with the operand's own IEEE semantics */\n"
    "#define isnan(x) ((x) != (x))\n#define isinf(x) (!isnan(x) && isnan((x) - (x)))\n"
    "#define isfinite(x) (!isnan((x) - (x)))\n"
    "#endif\n";

static const char H_ASSERT[] =
    "#ifndef __CM_ASSERT_H\n#define __CM_ASSERT_H\n"
    "#ifdef NDEBUG\n#define assert(e) ((void)0)\n#else\n"
    "#ifdef _WIN32\nvoid _assert(const char *msg, const char *file, unsigned line);\n"
    "#define assert(e) ((e) ? (void)0 : _assert(#e, __FILE__, __LINE__))\n"
    "#else\n_Noreturn void __assert_fail(const char *expr, const char *file, unsigned line, const char *func);\n"
    "#define assert(e) ((e) ? (void)0 : __assert_fail(#e, __FILE__, __LINE__, __func__))\n#endif\n"
    "#endif\n#define static_assert _Static_assert\n"
    "#endif\n";

static const char H_TIME[] =
    "#ifndef __CM_TIME_H\n#define __CM_TIME_H\n#include <stddef.h>\n"
    "#ifdef _WIN32\ntypedef long long time_t;\ntypedef long clock_t;\n#define CLOCKS_PER_SEC 1000\n"
    "time_t _time64(time_t *t);\n#define time(t) _time64(t)\n"
    "#else\ntypedef long time_t;\ntypedef long clock_t;\n#define CLOCKS_PER_SEC 1000000L\ntime_t time(time_t *t);\n#endif\n"
    "clock_t clock(void);\n"
    "#endif\n";

static const char H_STDARG[] =
    "#ifndef __CM_STDARG_H\n#define __CM_STDARG_H\n"
    "#error \"<stdarg.h> (user-defined variadic functions) is not supported yet in Extended C mode\"\n"
    "#endif\n";

static const struct {
  const char *name;
  const char *text;
} HEADERS[] = {
    {"stddef.h", H_STDDEF}, {"stdbool.h", H_STDBOOL}, {"stdint.h", H_STDINT}, {"limits.h", H_LIMITS},
    {"stdio.h", H_STDIO},   {"stdlib.h", H_STDLIB},   {"string.h", H_STRING}, {"ctype.h", H_CTYPE},
    {"math.h", H_MATH},     {"assert.h", H_ASSERT},   {"time.h", H_TIME},     {"stdarg.h", H_STDARG},
};

const char *c17_builtin_header(const char *name) {
  for (size_t i = 0; i < sizeof(HEADERS) / sizeof(*HEADERS); i++) {
    if (strcmp(HEADERS[i].name, name) == 0) {
      return HEADERS[i].text;
    }
  }
  return NULL;
}

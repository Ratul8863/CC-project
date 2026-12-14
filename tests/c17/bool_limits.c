#include <stdio.h>
#include <stdbool.h>
#include <limits.h>
#include <stdint.h>
bool is_even(int n) { return n % 2 == 0; }
int main(void) {
    bool t = true, f = false;
    bool b = 42;
    printf("%d %d %d %d\n", t, f, b, is_even(10));
    bool z = 0.0;
    printf("%d\n", z);
    printf("%d %d\n", CHAR_MAX, SCHAR_MIN);
    printf("%d %d %u\n", SHRT_MAX, SHRT_MIN, USHRT_MAX);
    printf("%lld %llu\n", LLONG_MAX, ULLONG_MAX);
    int32_t i32 = INT32_MAX;
    uint8_t u8 = 300;
    int64_t i64 = INT64_MIN;
    printf("%d %d %lld\n", i32, u8, i64);
    return 0;
}

#include <stdio.h>

static void print_number(int n) {
    if (n >= 10)
        print_number(n / 10);
    putchar('0' + n % 10);
}

int main(void) {
    int composite[51] = {0};
    int i, j;
    puts("Primes through 50");
    for (i = 2; i <= 50; ++i) {
        if (composite[i])
            continue;
        print_number(i);
        putchar('\n');
        for (j = i * i; j <= 50; j += i)
            composite[j] = 1;
    }
    return 0;
}

#include <stdio.h>
#include <ulib.h>

int main(void)
{
    int numerator = 1, denominator = 0, result;

    // Exercise the RISC-V DIVW rule. Division by zero in C is undefined.
    asm volatile("divw %0, %1, %2" : "=r"(result) : "r"(numerator), "r"(denominator));
    assert(result == -1);
    cprintf("value is %d.\n", result);
    return 0;
}

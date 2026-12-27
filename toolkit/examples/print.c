// A program that only prints. It has main(), like the ones in books about C, and Moki Code gives it a window.
#include <stdio.h>
#include <math.h>

int main(void)
{
    int i;

    printf("Number   Squared   Square root\n");
    printf("------------------------------\n");
    for (i = 1; i <= 20; i++) {
        printf("%4d   %7d   %11.4f\n", i, i * i, sqrt(i));
    }
    return 0;
}

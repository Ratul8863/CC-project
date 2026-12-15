#include <stdio.h>
int main(void) {
    int choice, balance = 100, amt;
    while (1) {
        if (scanf("%d", &choice) != 1) break;
        if (choice == 0) { printf("bye\n"); break; }
        switch (choice) {
        case 1: printf("balance %d\n", balance); break;
        case 2: scanf("%d", &amt); balance += amt; printf("deposited %d\n", amt); break;
        case 3:
            scanf("%d", &amt);
            if (amt > balance) { printf("insufficient\n"); continue; }
            balance -= amt; printf("withdrew %d\n", amt);
            break;
        default: printf("invalid\n");
        }
    }
    return balance > 0 ? 0 : 1;
}

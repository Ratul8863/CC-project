#include <stdio.h>
#include <string.h>
typedef struct { int id; char owner[20]; double balance; } Account;
int withdraw(Account *a, double amt) { if (amt > a->balance) return 0; a->balance -= amt; return 1; }
void deposit(Account *a, double amt) { a->balance += amt; }
Account open(int id, const char *who) { Account a; a.id = id; strcpy(a.owner, who); a.balance = 0; return a; }
int main(void) {
    Account accs[2];
    accs[0] = open(1, "Ravi");
    accs[1] = open(2, "Sara");
    deposit(&accs[0], 100);
    deposit(&accs[1], 50.5);
    printf("%d\n", withdraw(&accs[0], 30));
    printf("%d\n", withdraw(&accs[1], 80));
    for (int i = 0; i < 2; i++) printf("#%d %s %.2f\n", accs[i].id, accs[i].owner, accs[i].balance);
    return 0;
}

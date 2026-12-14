#include <stdio.h>
#include <string.h>
struct Point { int x, y; };
typedef struct { char name[16]; int age; double score; } Student;
union Num { int i; unsigned char b[4]; };
enum Color { RED, GREEN = 5, BLUE };
struct Point make(int x, int y) { struct Point p; p.x = x; p.y = y; return p; }
int dist2(struct Point a, struct Point b) { int dx = a.x - b.x, dy = a.y - b.y; return dx * dx + dy * dy; }
void birthday(Student *s) { s->age++; }
int main(void) {
    struct Point p = {3, 4}, o = make(0, 0);
    Student s;
    strcpy(s.name, "Ada");
    s.age = 36;
    s.score = 91.5;
    birthday(&s);
    Student t = s;
    t.age = 1;
    union Num n;
    n.i = 0x01020304;
    enum Color c = BLUE;
    struct Point arr[2] = {{1, 2}, {5, 6}};
    printf("%d %s %d %.1f %d\n", dist2(p, o), s.name, s.age, s.score, t.age);
    printf("%d %d %d %d\n", n.b[0], c, GREEN, (int)sizeof(struct Point));
    printf("%d %d\n", arr[1].y, (&arr[0])->x);
    return 0;
}

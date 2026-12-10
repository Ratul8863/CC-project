from pathlib import Path

ex = Path(__file__).resolve().parents[1] / "examples"
FILES = {
    "p_divrem.cm": """int main(void) {
    int q = 17 / -3;
    int r = 17 % 3;
    if (q != -5) return 1;
    if (r != 2) return 2;
    return 0;
}
""",
    "p_unary.cm": """int main(void) {
    int x = 5;
    if (-x != -5) return 1;
    if (!0 != 1) return 2;
    if (!3 != 0) return 3;
    return 0;
}
""",
    "p_assign.cm": """int main(void) {
    int x = 1;
    int y = x = x + 2;
    if (x != 3) return 1;
    if (y != 3) return 2;
    return 0;
}
""",
    "p_sidefx.cm": """int bump(int x) { return x + 1; }
int main(void) {
    int a = 1;
    int b = bump(a) + bump(a);
    if (b != 4) return 1;
    return 0;
}
""",
    "p_ifelse.cm": """int main(void) {
    int x = 0;
    if (0) { x = 1; } else { x = 2; }
    if (x != 2) return 1;
    return 0;
}
""",
    "p_nested_loop.cm": """int main(void) {
    int s = 0;
    int i = 0;
    while (i < 3) {
        int j = 0;
        while (j < 3) {
            s = s + 1;
            j = j + 1;
        }
        i = i + 1;
    }
    if (s != 9) return 1;
    return 0;
}
""",
    "p_break.cm": """int main(void) {
    int i = 0;
    while (1) {
        if (i == 3) break;
        i = i + 1;
    }
    if (i != 3) return 1;
    return 0;
}
""",
    "p_continue.cm": """int main(void) {
    int i = 0;
    int s = 0;
    while (i < 5) {
        i = i + 1;
        if (i == 3) continue;
        s = s + i;
    }
    if (s != 12) return 1;
    return 0;
}
""",
    "p_for_empty.cm": """int main(void) {
    int i = 0;
    int s = 0;
    for (; i < 3; i = i + 1) {
        s = s + 1;
    }
    if (s != 3) return 1;
    return 0;
}
""",
    "p_shadow.cm": """int main(void) {
    int x = 1;
    {
        int x = 2;
        if (x != 2) return 1;
    }
    if (x != 1) return 2;
    return 0;
}
""",
    "p_proto.cm": """int add(int a, int b);
int main(void) {
    if (add(2, 3) != 5) return 1;
    return 0;
}
int add(int a, int b) { return a + b; }
""",
    "p_void.cm": """int g;
void set(int x) { g = x; }
int main(void) {
    set(7);
    if (g != 7) return 1;
    return 0;
}
""",
    "p_sixparams.cm": """int sum6(int a, int b, int c, int d, int e, int f) {
    return a + b + c + d + e + f;
}
int main(void) {
    if (sum6(1,2,3,4,5,6) != 21) return 1;
    return 0;
}
""",
    "p_early_return.cm": """int main(void) {
    if (1) return 1;
    return 0;
}
""",
    "p_relops.cm": """int main(void) {
    if (!(1 < 2)) return 1;
    if (!(2 <= 2)) return 2;
    if (!(3 > 2)) return 3;
    if (!(3 >= 3)) return 4;
    if (!(4 == 4)) return 5;
    if (!(4 != 5)) return 6;
    return 0;
}
""",
    "p_logic.cm": """int main(void) {
    if (!(1 && 2)) return 1;
    if (0 && 1) return 2;
    if (!(0 || 1)) return 3;
    if (0 || 0) return 4;
    return 0;
}
""",
    "p_parens.cm": """int main(void) {
    if ((1 + 2) * 3 != 9) return 1;
    if (1 + (2 * 3) != 7) return 2;
    return 0;
}
""",
    "p_nested_if.cm": """int main(void) {
    int x = 0;
    if (1) {
        if (0) x = 1; else x = 2;
    }
    if (x != 2) return 1;
    return 0;
}
""",
    "p_while_break.cm": """int main(void) {
    int n = 0;
    while (n < 10) {
        n = n + 1;
        if (n == 4) break;
    }
    if (n != 4) return 1;
    return 0;
}
""",
    "p_for_cont.cm": """int main(void) {
    int s = 0;
    for (int i = 0; i < 5; i = i + 1) {
        if (i == 2) continue;
        s = s + i;
    }
    if (s != 8) return 1;
    return 0;
}
""",
    "p_call_chain.cm": """int f(int x) { return x + 1; }
int g(int x) { return f(f(x)); }
int main(void) {
    if (g(1) != 3) return 1;
    return 0;
}
""",
    "p_many_locals.cm": """int main(void) {
    int a0=0; int a1=1; int a2=2; int a3=3; int a4=4;
    int a5=5; int a6=6; int a7=7; int a8=8; int a9=9;
    int b0=10; int b1=11; int b2=12; int b3=13; int b4=14;
    int b5=15; int b6=16; int b7=17; int b8=18; int b9=19;
    if (a0+a9+b0+b9 != 38) return 1;
    return 0;
}
""",
    "p_void.cm": """void bump(int x) {
    return;
}

int main(void) {
    bump(1);
    return 0;
}
""",
}

def main() -> None:
    for name, src in FILES.items():
        (ex / name).write_text(src, encoding="utf-8", newline="\n")
    print("wrote", len(FILES))


if __name__ == "__main__":
    main()

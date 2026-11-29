// Longest Collatz chain start below 30
int steps(int n) {
    int c = 0;
    while (n != 1) {
        if (n % 2 == 0) n = n / 2;
        else n = 3 * n + 1;
        c = c + 1;
    }
    return c;
}

int main() {
    int best = 0, best_n = 1;
    for (int i = 1; i < 30; i = i + 1) {
        int s = steps(i);
        if (s > best) { best = s; best_n = i; }
    }
    print(best_n);
    print(best);
    return 0;
}

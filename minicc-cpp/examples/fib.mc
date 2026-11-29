// Recursive Fibonacci
int fib(int n) {
    if (n < 2) return n;
    return fib(n - 1) + fib(n - 2);
}

int main() {
    for (int i = 0; i < 15; i = i + 1) {
        print(fib(i));
    }
    return 0;
}

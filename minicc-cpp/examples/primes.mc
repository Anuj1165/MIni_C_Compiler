// Count and print primes below 50 (nested loops, break/continue, && and ||)
int is_prime(int n) {
    if (n < 2) return 0;
    int d = 2;
    while (d * d <= n) {
        if (n % d == 0) return 0;
        d = d + 1;
    }
    return 1;
}

int main() {
    int count = 0;
    for (int n = 0; n < 50; n = n + 1) {
        if (!is_prime(n)) continue;
        print(n);
        count = count + 1;
    }
    print(count);
    return 0;
}

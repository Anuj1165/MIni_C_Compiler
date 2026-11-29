int gcd(int a, int b) {
    while (b != 0) {
        int t = b;
        b = a % b;
        a = t;
    }
    return a;
}

void show(int x) { print(x); }

int main() {
    show(gcd(48, 18));
    show(gcd(17, 5));
    show(gcd(1071, 462));
    return 0;
}

// Showcases all four optimizations.  Try:
//   python -m minicc examples/optdemo.mc --emit-ir --stats
int square(int x) { return x * x; }

int main() {
    int a = 4 * 8 + 2;          // constant folding           -> 34
    int b = a;                  // copy propagation
    int c = b * 2;              // propagation + folding      -> 68
    int unused = c * 100;       // dead store (eliminated)
    int sum = 0;
    int i = 0;
    while (i < 100) {
        sum = sum + i * 8;      // strength reduction: i*8 -> i<<3
        sum = sum + i * 1;      // algebraic identity: i*1 -> i
        i = i + 1;
    }
    if (0) { print(12345); }    // unreachable code
    print(sum);
    print(square(c));
    return 0;
}

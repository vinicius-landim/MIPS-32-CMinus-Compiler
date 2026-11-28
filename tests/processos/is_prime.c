int is_prime_no_modulo(int n) {
    int quotient;
    int reconstructed;
    int i;
    i = 2;
    if (n <= 1) {
        return 0;
    }
    if (n == 2) {
        return 1;
    }

    
   while(i * i <= n){
        quotient = n / i; 
        reconstructed = quotient * i;
        if (n == reconstructed) {
            return 0;
        }
        i = i+1;
    }
    
    return 1;
}

void main(void) {
    int n;
    n = input();
    output(is_prime_no_modulo(n));
}

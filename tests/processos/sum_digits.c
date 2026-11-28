int sum_digits(int n){
    int next_n;
    int digit;

    if(n == 0){
        return 0;
    }

    next_n = n/10;
    digit = n-(next_n*10);

    return digit + sum_digits(next_n);
}

void main(void){
    int n;
    int res;

    n = input();
    res = sum_digits(n);
    output(res);
}
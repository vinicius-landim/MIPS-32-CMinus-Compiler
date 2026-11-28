int is_palindrome(int num){
    int original;
    int reversed;
    int temp;
    int digit;

    if(num < 0){
        return 0; 
    }

    original = num;
    reversed = 0;
    temp = num;

    while(temp > 0){
        digit = temp - ((temp/10)*10);
        reversed = (reversed*10) + digit;
        temp = temp/10;
    }

    if(original == reversed){
        return 1;
    }
    
    return 0;
}

void main(void){
    int num;
    int res;

    num = input();
    res = is_palindrome(num);
    output(res);
}
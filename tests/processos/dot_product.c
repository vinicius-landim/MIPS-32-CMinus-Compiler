void insert_vet(int vet[]){
    int i;
    i=0;
    while(i<3){
        vet[i] = input();
        i=i+1;
    }
}

int dot_product(int vet_a[], int vet_b[]){
    int sum;
    int i;

    sum = 0;
    i = 0;

    while(i < 3){
        sum = sum + (vet_a[i] * vet_b[i]);
        i = i + 1;
    }

    return sum;
}

void main(void){
    int vet_a[3];
    int vet_b[3];
    int res;

    insert_vet(vet_a);
    insert_vet(vet_b);

    res = dot_product(vet_a, vet_b);
    output(res);
}
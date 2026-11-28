int buscaBinaria(int v[], int n, int x) {
    int e;
    int m;
    int d;
    
    e = 0;
    d = n - 1;
    
    while (e <= d) {
        m = (e + d) / 2;
        
        if (v[m] == x)
        return m;
        
        if (v[m] < x)
        e = m + 1;
        else
        d = m - 1;
    }
    
    return -1;
}

void main(void) {
    int x;
    int vetor[5];

    vetor[0] = 1;
    vetor[1] = 2;
    vetor[2] = 4;
    vetor[3] = 8;
    vetor[4] = 16;

    x = input();
    output(buscaBinaria(vetor, 5, x));
}
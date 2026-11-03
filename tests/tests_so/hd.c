/*
 * Teste de escrita e leitura no HD
 *
 * Usa a trilha 13, que esta livre (nao contem o SO nem programas).
 * Cada output() trava ate o botao: anote o valor do display e aperte
 * o botao para ir ao proximo teste.
 *
 * Valores esperados no display, em ordem:
 *   1234  -> teste 1: escrita seguida de leitura
 *   1234  -> teste 2: escrever em outro setor nao altera este
 *   5678  -> teste 3: a segunda escrita foi para o setor certo
 *   1     -> teste 4: leitura do conteudo inicial (tabela de arquivos)
 *   42    -> teste 5: sobrescrever um valor
 *   10    -> teste 6: 10 escritas/leituras em laco, todas corretas
 *   9999  -> fim
 */

int TEST_TRACK;
int FILE_TABLE_TRACK;

void main(void){
    int value;
    int i;
    int correct;

    TEST_TRACK = 13;
    FILE_TABLE_TRACK = 2;

    /* Teste 1: escrita seguida de leitura */
    hd_write(1234, TEST_TRACK, 5);
    value = hd_read(TEST_TRACK, 5);
    output(value);

    /* Teste 2: escrever no setor 6 nao altera o setor 5 */
    hd_write(5678, TEST_TRACK, 6);
    value = hd_read(TEST_TRACK, 5);
    output(value);

    /* Teste 3: o setor 6 recebeu o valor */
    value = hd_read(TEST_TRACK, 6);
    output(value);

    /* Teste 4: a leitura do conteudo inicial continua funcionando */
    value = hd_read(FILE_TABLE_TRACK, 0);
    output(value);

    /* Teste 5: sobrescrever o setor 5 */
    hd_write(42, TEST_TRACK, 5);
    value = hd_read(TEST_TRACK, 5);
    output(value);

    /* Teste 6: trilha e setor vindos de variaveis, em laco */
    i = 0;
    while(i < 10){
        hd_write(i * 10 + 7, TEST_TRACK, 100 + i);
        i = i + 1;
    }

    i = 0;
    correct = 0;
    while(i < 10){
        if(hd_read(TEST_TRACK, 100 + i) == i * 10 + 7){
            correct = correct + 1;
        }
        i = i + 1;
    }
    output(correct);

    output(9999);
}
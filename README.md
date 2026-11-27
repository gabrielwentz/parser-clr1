# Parser CLR(1)

Trabalho de Compiladores. Aluno: Gabriel Wentz Rocha.

O programa lê uma gramática de um arquivo, monta a coleção de itens LR(1) e a tabela ACTION/GOTO, e depois analisa as cadeias digitadas.

## Compilar

```
g++ -std=c++17 -o clr1 clr1.cpp
```

## Rodar

```
./clr1 gramatica.txt
```

Sem argumento ele usa `gramatica.txt`. Digite a cadeia com os símbolos separados por espaço (`eps` para a cadeia vazia). Linha em branco encerra.

Na pasta `exemplos` há outras gramáticas de teste.

## Formato da gramática

Uma produção por linha, com `->` entre os lados e `|` entre as alternativas. Os símbolos são separados por espaço. O lado esquerdo da primeira linha é o símbolo inicial, quem aparece do lado esquerdo é não terminal e o resto é terminal. A palavra vazia é `eps`. Linhas em branco ou começando com `#` são ignoradas.

```
S -> C C
C -> c C | d
```

## Exemplo

Cadeia `c d d` com a gramática acima:

```
Passo Pilha                   Entrada                 Acao
1     0                       c d d $                 shift 3
2     0 3                     d d $                   shift 4
3     0 3 4                   d $                     reduce C -> d
4     0 3 8                   d $                     reduce C -> c C
5     0 2                     d $                     shift 7
6     0 2 7                   $                       reduce C -> d
7     0 2 5                   $                       reduce S -> C C
8     0 1                     $                       aceitar
Cadeia aceita.
```

Já a cadeia `c d` dá erro sintático.

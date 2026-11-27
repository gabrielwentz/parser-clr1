// Parser CLR(1) - trabalho de Compiladores
// Compilar: g++ -std=c++17 -o clr1 clr1.cpp
// Executar: ./clr1 gramatica.txt

#include <algorithm>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace std;

const string FIM = "$";
const string EPS = "eps";

struct Producao {
    string esq;
    vector<string> dir;
};

// Item LR(1): producao, posicao do ponto e terminal de lookahead
struct Item {
    int prod;
    int ponto;
    string la;

    bool operator<(const Item& o) const {
        if (prod != o.prod) return prod < o.prod;
        if (ponto != o.ponto) return ponto < o.ponto;
        return la < o.la;
    }
};

typedef set<Item> Estado;

vector<Producao> prods;                 // prods[0] e a producao aumentada S' -> S
set<string> naoTerminais;
set<string> terminais;
map<string, set<string>> primeiro;      // FIRST dos nao terminais
set<string> anulavel;                   // nao terminais que derivam vazio

vector<Estado> estados;
map<Estado, int> indiceEstado;
map<pair<int, string>, int> transicoes;

vector<map<string, string>> action;     // "s3", "r2" ou "acc"
vector<map<string, int>> gotoTab;
bool temConflito = false;

bool ehNaoTerminal(const string& s) { return naoTerminais.count(s) > 0; }

string aparar(const string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

// le o arquivo e monta a gramatica aumentada
bool lerGramatica(const string& arquivo) {
    ifstream in(arquivo);
    if (!in) {
        cerr << "Nao foi possivel abrir o arquivo: " << arquivo << endl;
        return false;
    }

    vector<Producao> lidas;
    string inicial;
    string linha;
    int numLinha = 0;

    while (getline(in, linha)) {
        numLinha++;
        linha = aparar(linha);
        if (linha.empty() || linha[0] == '#') continue;

        size_t seta = linha.find("->");
        if (seta == string::npos) {
            cerr << "Linha " << numLinha << ": falta o \"->\"" << endl;
            return false;
        }
        string esq = aparar(linha.substr(0, seta));
        if (esq.empty() || esq.find(' ') != string::npos) {
            cerr << "Linha " << numLinha << ": lado esquerdo invalido" << endl;
            return false;
        }
        if (inicial.empty()) inicial = esq;
        naoTerminais.insert(esq);

        string resto = linha.substr(seta + 2);
        stringstream alternativas(resto);
        string alt;
        while (getline(alternativas, alt, '|')) {
            Producao p;
            p.esq = esq;
            stringstream simbolos(alt);
            string s;
            while (simbolos >> s) {
                if (s != EPS) p.dir.push_back(s);
            }
            lidas.push_back(p);
        }
    }

    if (lidas.empty()) {
        cerr << "Gramatica vazia." << endl;
        return false;
    }

    // gramatica aumentada: S' -> S
    string novoInicial = inicial + "'";
    prods.push_back({novoInicial, {inicial}});
    naoTerminais.insert(novoInicial);
    for (auto& p : lidas) prods.push_back(p);

    for (auto& p : prods)
        for (auto& s : p.dir)
            if (!ehNaoTerminal(s)) terminais.insert(s);

    return true;
}

// FIRST e anulaveis, repete ate nao mudar mais
void calcularFirst() {
    bool mudou = true;
    while (mudou) {
        mudou = false;
        for (auto& p : prods) {
            bool todosAnulaveis = true;
            for (auto& X : p.dir) {
                if (!ehNaoTerminal(X)) {
                    if (primeiro[p.esq].insert(X).second) mudou = true;
                    todosAnulaveis = false;
                    break;
                }
                set<string> f = primeiro[X];  // copia, X pode ser igual a p.esq
                for (auto& t : f)
                    if (primeiro[p.esq].insert(t).second) mudou = true;
                if (!anulavel.count(X)) {
                    todosAnulaveis = false;
                    break;
                }
            }
            if (todosAnulaveis && anulavel.insert(p.esq).second) mudou = true;
        }
    }
}

// FIRST de (beta[de..fim] a)
set<string> firstDaSequencia(const vector<string>& beta, size_t de, const string& a) {
    set<string> r;
    for (size_t i = de; i < beta.size(); i++) {
        const string& X = beta[i];
        if (!ehNaoTerminal(X)) {
            r.insert(X);
            return r;
        }
        for (auto& t : primeiro[X]) r.insert(t);
        if (!anulavel.count(X)) return r;
    }
    r.insert(a);
    return r;
}

// closure de um conjunto de itens LR(1)
Estado fechamento(Estado I) {
    vector<Item> pilha(I.begin(), I.end());
    while (!pilha.empty()) {
        Item it = pilha.back();
        pilha.pop_back();
        const Producao& p = prods[it.prod];
        if (it.ponto >= (int)p.dir.size()) continue;

        const string& B = p.dir[it.ponto];
        if (!ehNaoTerminal(B)) continue;

        set<string> lookaheads = firstDaSequencia(p.dir, it.ponto + 1, it.la);
        for (int k = 0; k < (int)prods.size(); k++) {
            if (prods[k].esq != B) continue;
            for (auto& b : lookaheads) {
                Item novo = {k, 0, b};
                if (I.insert(novo).second) pilha.push_back(novo);
            }
        }
    }
    return I;
}

// goto(I, X)
Estado irPara(const Estado& I, const string& X) {
    Estado J;
    for (auto& it : I) {
        const Producao& p = prods[it.prod];
        if (it.ponto < (int)p.dir.size() && p.dir[it.ponto] == X)
            J.insert({it.prod, it.ponto + 1, it.la});
    }
    return fechamento(J);
}

// gera todos os estados a partir do estado inicial
void construirColecao() {
    Estado inicial = fechamento({{0, 0, FIM}});
    estados.push_back(inicial);
    indiceEstado[inicial] = 0;

    for (size_t i = 0; i < estados.size(); i++) {
        Estado atual = estados[i];

        // simbolos depois do ponto, na ordem em que aparecem
        vector<string> simbolos;
        for (auto& it : atual) {
            const Producao& p = prods[it.prod];
            if (it.ponto < (int)p.dir.size()) {
                const string& X = p.dir[it.ponto];
                if (find(simbolos.begin(), simbolos.end(), X) == simbolos.end())
                    simbolos.push_back(X);
            }
        }

        for (auto& X : simbolos) {
            Estado J = irPara(atual, X);
            if (J.empty()) continue;
            int j;
            auto f = indiceEstado.find(J);
            if (f == indiceEstado.end()) {
                j = estados.size();
                estados.push_back(J);
                indiceEstado[J] = j;
            } else {
                j = f->second;
            }
            transicoes[{(int)i, X}] = j;
        }
    }
}

// coloca a acao na tabela e avisa se ja tinha outra
void colocarAcao(int estado, const string& a, const string& acao) {
    auto f = action[estado].find(a);
    if (f != action[estado].end() && f->second != acao) {
        cout << "CONFLITO no estado " << estado << " com o simbolo " << a << ": "
             << f->second << " e " << acao << endl;
        temConflito = true;
        return;
    }
    action[estado][a] = acao;
}

// preenche ACTION e GOTO
void construirTabela() {
    int n = estados.size();
    action.assign(n, {});
    gotoTab.assign(n, {});

    for (int i = 0; i < n; i++) {
        for (auto& it : estados[i]) {
            const Producao& p = prods[it.prod];
            if (it.ponto < (int)p.dir.size()) {
                const string& X = p.dir[it.ponto];
                if (!ehNaoTerminal(X)) {
                    int j = transicoes[{i, X}];
                    colocarAcao(i, X, "s" + to_string(j));
                }
            } else if (it.prod == 0) {
                if (it.la == FIM) colocarAcao(i, FIM, "acc");
            } else {
                colocarAcao(i, it.la, "r" + to_string(it.prod));
            }
        }
    }

    for (auto& t : transicoes) {
        const string& X = t.first.second;
        if (ehNaoTerminal(X)) gotoTab[t.first.first][X] = t.second;
    }
}

string textoProducao(int k) {
    string s = prods[k].esq + " ->";
    if (prods[k].dir.empty()) s += " eps";
    for (auto& x : prods[k].dir) s += " " + x;
    return s;
}

void imprimirProducoes() {
    cout << "Producoes (a 0 e a aumentada):" << endl;
    for (int k = 0; k < (int)prods.size(); k++)
        cout << "  (" << k << ") " << textoProducao(k) << endl;
    cout << endl;
}

void imprimirEstados() {
    cout << "Colecao canonica de itens LR(1): " << estados.size() << " estados" << endl;
    for (int i = 0; i < (int)estados.size(); i++) {
        cout << "I" << i << ":" << endl;

        // junta itens que so mudam o lookahead, nucleo primeiro
        vector<pair<int, int>> ordem;
        map<pair<int, int>, vector<string>> las;
        for (int fase = 0; fase < 2; fase++) {
            for (auto& it : estados[i]) {
                bool nucleo = (it.ponto > 0 || it.prod == 0);
                if (nucleo != (fase == 0)) continue;
                pair<int, int> chave = {it.prod, it.ponto};
                if (!las.count(chave)) ordem.push_back(chave);
                las[chave].push_back(it.la);
            }
        }

        for (auto& chave : ordem) {
            const Producao& p = prods[chave.first];
            string s = "  [" + p.esq + " ->";
            for (int k = 0; k <= (int)p.dir.size(); k++) {
                if (k == chave.second) s += " .";
                if (k < (int)p.dir.size()) s += " " + p.dir[k];
            }
            s += ", ";
            for (size_t k = 0; k < las[chave].size(); k++) {
                if (k > 0) s += "/";
                s += las[chave][k];
            }
            s += "]";
            cout << s << endl;
        }
    }
    cout << endl;

    cout << "Transicoes:" << endl;
    for (auto& t : transicoes)
        cout << "  goto(I" << t.first.first << ", " << t.first.second << ") = I" << t.second << endl;
    cout << endl;
}

void imprimirTabela() {
    vector<string> colT(terminais.begin(), terminais.end());
    colT.push_back(FIM);
    vector<string> colN;
    for (auto& n : naoTerminais)
        if (n != prods[0].esq) colN.push_back(n);

    const int L = 8;
    cout << "Tabela ACTION / GOTO:" << endl;
    cout << left << setw(L) << "Estado";
    for (auto& t : colT) cout << setw(L) << t;
    for (auto& n : colN) cout << setw(L) << n;
    cout << endl;

    for (int i = 0; i < (int)estados.size(); i++) {
        cout << left << setw(L) << i;
        for (auto& t : colT) {
            auto f = action[i].find(t);
            cout << setw(L) << (f == action[i].end() ? "" : f->second);
        }
        for (auto& n : colN) {
            auto f = gotoTab[i].find(n);
            cout << setw(L) << (f == gotoTab[i].end() ? "" : to_string(f->second));
        }
        cout << endl;
    }
    cout << endl;
}

string juntar(const vector<string>& v, size_t de) {
    string s;
    for (size_t i = de; i < v.size(); i++) {
        if (i > de) s += " ";
        s += v[i];
    }
    return s;
}

// analisa a cadeia mostrando cada passo
bool analisar(vector<string> entrada) {
    entrada.push_back(FIM);
    vector<int> pilha = {0};
    size_t pos = 0;
    int passo = 1;

    cout << left << setw(6) << "Passo" << setw(24) << "Pilha" << setw(24) << "Entrada"
         << "Acao" << endl;

    while (true) {
        int s = pilha.back();
        const string& a = entrada[pos];

        string pilhaTxt;
        for (size_t i = 0; i < pilha.size(); i++) {
            if (i > 0) pilhaTxt += " ";
            pilhaTxt += to_string(pilha[i]);
        }
        string restoTxt = juntar(entrada, pos);

        auto f = action[s].find(a);
        if (f == action[s].end()) {
            cout << left << setw(6) << passo << setw(24) << pilhaTxt << setw(24) << restoTxt
                 << "erro" << endl;
            cout << "Erro sintatico: simbolo \"" << a << "\" inesperado na posicao " << pos + 1
                 << " (estado " << s << ")." << endl;
            return false;
        }

        const string& acao = f->second;
        string descricao;
        if (acao == "acc") {
            descricao = "aceitar";
        } else if (acao[0] == 's') {
            descricao = "shift " + acao.substr(1);
        } else {
            descricao = "reduce " + textoProducao(stoi(acao.substr(1)));
        }
        cout << left << setw(6) << passo << setw(24) << pilhaTxt << setw(24) << restoTxt
             << descricao << endl;

        if (acao == "acc") {
            cout << "Cadeia aceita." << endl;
            return true;
        }
        if (acao[0] == 's') {
            pilha.push_back(stoi(acao.substr(1)));
            pos++;
        } else {
            const Producao& p = prods[stoi(acao.substr(1))];
            for (size_t k = 0; k < p.dir.size(); k++) pilha.pop_back();
            int topo = pilha.back();
            pilha.push_back(gotoTab[topo][p.esq]);
        }
        passo++;
    }
}

int main(int argc, char* argv[]) {
    string arquivo = (argc > 1) ? argv[1] : "gramatica.txt";

    if (!lerGramatica(arquivo)) return 1;

    calcularFirst();
    construirColecao();
    construirTabela();

    imprimirProducoes();
    imprimirEstados();
    imprimirTabela();

    if (temConflito) {
        cout << "A gramatica tem conflitos, entao nao e CLR(1)." << endl;
        return 1;
    }
    cout << "Gramatica CLR(1): sem conflitos na tabela." << endl << endl;

    cout << "Digite a cadeia (simbolos separados por espaco, \"eps\" para a cadeia vazia)." << endl;
    cout << "Linha em branco encerra." << endl;
    string linha;
    while (true) {
        cout << "> ";
        if (!getline(cin, linha)) break;
        linha = aparar(linha);
        if (linha.empty()) break;

        vector<string> tokens;
        if (linha != EPS) {
            stringstream ss(linha);
            string t;
            while (ss >> t) tokens.push_back(t);
        }
        analisar(tokens);
        cout << endl;
    }
    return 0;
}

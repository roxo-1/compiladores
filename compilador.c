#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdbool.h> 

#define MAX_LEXEMA 128
char lexemaAtual[MAX_LEXEMA];
// #define OP_ASSIGN 5
// #define OP_NE     6
FILE *arquivoSaida = NULL;
int contadorKeyword = 0;
//Saída MEPA
FILE *saida_mepa = NULL;
static int contadorRotulo = 0;

// esses dois enum tiveram que vir para cima do struct Token, porque o C
// não deixa usar um tipo antes dele existir (dava erro de compilação
// "unknown type name" quando eu deixei embaixo)

typedef enum {
    TOKEN_EOF = 0,
    TOKEN_ID,
    TOKEN_NUM_INT,
    TOKEN_NUM_FLOAT,
    TOKEN_OP_REL,
    TOKEN_OP_ARIT,
    TOKEN_OP_LOG,
    TOKEN_OP_ATRIBUTION,
    TOKEN_KEYWORD,
    TOKEN_DELIMITADORES,
    TOKEN_COMENTARIO,
    TOKEN_BOOLEANO,
} TokenNome;


typedef enum {
    TRUE, // verdadeiro
    FALSO, // falso
} Booleano;

typedef enum {
    OP_LT, // <
    OP_LE, // <=
    OP_EQ, // ==
    OP_GT, // >
    OP_GE, // >= 
    OP_DIF, // <>
} OpRelType;

typedef enum {
    OP_SUM, // +
    OP_MINUS, // -
    OP_DIV, // /
    OP_MULT, // * 
    OP_DIV_INT, // divisao inteira (barra invertida), usada no teste CalculadoraBasica
} OpAritType;


typedef enum {
    OP_E, // E
    OP_OU, // OU
} OpLogType;


typedef enum {
    OP_AT, // E
} OpAtribuition;

typedef enum {
    comentario, // E
} Comentario;

typedef enum {
    abreParenteses,
    fechaParenteses,
    abreColchetes,
    fechaColchetes,
    aspas,
    virgula,
    doisPontos,
    pontoVirgula, // ;   (lista de Delimitador do relatorio)
    pontoPonto,   // ..  (limites do vetor)
} Delimitadores;

// nó da lista encadeada para a tabela de simbolos
typedef struct _TNo {
    char ID [21];
    int endereco;
    char tipo [7];
    char tipoSemantico[15]; // Armazena inteiro, real, caractere, logico
    bool usada;
    int linhaDeclaracao;
    bool declarada;         // Marca se passou pelo bloco var
    bool ehFuncao; // Marca se o identificador foi declarado como função
    bool ehProcedimento; // Marca se o identificador foi declarado como procedimento
    int rotuloMepa;
    int qtdParametros; // Quantidade de parâmetros declarados pela rotina
    struct _TNo *prox;
} TNo;

// Buffer para gerenciar múltiplas variáveis na mesma linha (ex: n1, n2: inteiro)
#define MAX_VAR_DECL 50
char bufferIdsDeclaracao[MAX_VAR_DECL][MAX_LEXEMA];
int qtdIdsDeclaracao = 0;

typedef struct {
    TokenNome type; //Nome do token
    bool textoEntreAspas;
    int line; // Para tratamento de erros

    union{
        TNo* table_index; // Índice para Tabela de Símbolos
        int int_value; //Valor literal convertido
        double float_value; //Valor literal convertido
        OpRelType op_rel; //operador relacional específico
        OpAritType op_arit;//operador aritmetico
        OpLogType op_log; // operador logico
        OpAtribuition op_at; // atribuicao
        Delimitadores delimitadores;
        Comentario comentario;
        Booleano booleano;
    } attribute;

} Token;

void erroSintatico(const char *msg); 
void nextToken(); 
const char *expressao(void);
void expressaoRelacional(); 
void expressaoAritmetica(); 
void termo(); 
void fator(); 
void variavel(); 
void atribuicao(TNo *destino);
void leitura(); 
void escrita(); 
void condicional(); 
void repeticaoPara(); 
void repeticaoEnquanto(); 
void chamada(); 
void retorno(); 
void comando(); 
void tipoBase(); 
void tipo(); 
void idLista(); 
void declaracaoLista(); 
void parametro(); 
void parametros(); 
void declaracaoVar(); 
void declaracaoProcedimento(); 
void declaracaoFuncao(); 
void algoritmo(); 
void declaracao();
void codigo();
// prototipos das funcoes novas
const char *operando(void);
int ehDelimitador(Delimitadores d);
void operandoSimples();
void condicaoSe();
void condicaoEnquanto();
void chamadaResto(TNo *rotina);
void declaracoesRotinas();
void imprimirTabelaSimbolos(FILE *saida);
bool estaNaTabela(const char *lexema);
void erroSemantico(const char *sequencia);
void iniciar_mepa();
void fechar_mepa();
void geradorCodigoIntermediario(const char *instrucao, const char *argumento);
int proximo_rotulo();
int busca_tabela_simbolos(char atributo_ID[]);

/*
 * TODO LIST - ETAPA 2: ANALISADOR LÉXICO (MINIVISUALG)

 * 1. GERENCIAMENTO DE ARQUIVO E ESTADO GLOBAL
 * [X] Configurar o ponteiro FILE para leitura do código fonte.
 * [X] Criar a variável global de controle de linha atual (inicializada em 1).
 * [X] Implementar as funções de ciclo de vida: abrir arquivo, checar EOF (fim de arquivo) e fechar arquivo.
*/
FILE *fonte = NULL; // Ponteiro para o arquivo de entrada
int linhaAtual = 1; // Contador de linha atual
char tipoRetornoFuncaoAtual[15] = "";
int pontoPendente = 0; // 1 se um '.' ja foi lido do arquivo mas ainda nao virou token
static TNo *funcaoAtualMepa = NULL;
static bool gerarCargaParametro(TNo *simbolo);

void iniciarAnalisador(FILE *arquivo) {
    fonte = arquivo;
    linhaAtual = 1;
    pontoPendente = 0;
}

int fimDoArquivo(){
    return(fonte == NULL || feof(fonte)); // retorna true se o arquivo for nulo ou se chegou no final do arquivo, representado pelo feof()
}

void fecharAnalisador(){ 
    if(fonte != NULL) {
        fclose(fonte);
        fonte = NULL;
    }
}

// preciso avisar pro compilador que essas 3 funções aqui embaixo existem
// (mesmo elas sendo definidas só lá na frente, nos itens 4 e 6), porque a
// proximoToken() já usa elas antes disso. se eu não avisar, o compilador
// dá erro de "declarado implicitamente" quando ele finalmente ve a
// função de verdade com um tipo diferente do que ele tinha "chutado"
TokenNome classificarPalavra(const char *lexema);
TNo* inserirTabelaSimbolos(const char *lexema);
void erroLexico(const char *sequencia);

/*
 *
 * 2. LIMPEZA DE ENTRADA (ESPAÇOS E COMENTÁRIOS)
 * [X] Implementar a lógica de leitura avançando caractere por caractere.
 * [X] Descartar espaços em branco, tabulações e quebras de linha (incrementando o contador de linha ao detectar '\n').
 * [X] Descartar comentários: ao identificar '//', ignorar todos os caracteres seguintes até encontrar uma quebra de linha.
 */

int peek() { // A função peek espia o próximo caractere sem consumi-lo do buffer
    int c = fgetc(fonte); // tal que c representa um charactere lido do arquivo fonte e o fgetc() lê o próximo caractere do arquivo fonte e retorna seu valor como um inteiro
    if (c != EOF) { 
        ungetc(c, fonte); // ele devolve o caractere lido para o fluxo
    }
    return c;
}

// le o proximo caractere do arquivo. Se sobrou um '.' lido antes, devolve ele primeiro.
int lerCaractere() {
    if (pontoPendente) {
        pontoPendente = 0;
        return '.';
    }
    return fgetc(fonte);
}

//Limpeza de Entrada
Token proximoToken() {
    Token token = {0};
    int c;

    while ((c = lerCaractere()) != EOF) {
        if (c == '\n') {
            linhaAtual++;
            continue;
        }

        if (isspace(c)) {
            continue;
        }

        // Ignora comentários no estilo //
        if (c == '/' && peek() == '/') {
            while ((c = fgetc(fonte)) != EOF && c != '\n');
            if (c == '\n') {
                linhaAtual++;
            }
            continue;
        }
        break;
    }

    if (c == EOF) {
        token.type = TOKEN_EOF;
        token.line = linhaAtual;
        return token;
    }

    token.line = linhaAtual;

    // Leitura de Palavras Reservadas e Identificadores
    // id comeca com letra: [a-zA-Z][a-zA-Z0-9_]*
    if (isalpha(c)) {
        char lexema[MAX_LEXEMA];
        int i = 0;
        lexema[i++] = (char)c;

        while (i < MAX_LEXEMA - 1 && (isalnum(peek()) || peek() == '_')) {
            lexema[i++] = (char)fgetc(fonte);
        }
        lexema[i] = '\0';

        // Guarda o texto lido na variável global sem alterar o struct Token
        strcpy(lexemaAtual, lexema);

        token.type = classificarPalavra(lexema);
        // char type[7];
        // strcpy(type, token.type); 
        if (token.type == TOKEN_ID) {
           token.attribute.table_index = inserirTabelaSimbolos(lexema);
        }
        // guarda qual operador logico / qual booleano foi lido
        else if (token.type == TOKEN_OP_LOG) {
            token.attribute.op_log = (strcmp(lexema, "E") == 0) ? OP_E : OP_OU;
        } else if (token.type == TOKEN_BOOLEANO) {
            token.attribute.booleano = (strcmp(lexema, "verdadeiro") == 0) ? TRUE : FALSO;
        }
        return token;
    }

    // Leitura de Números (Inteiros e Reais)
    if (isdigit(c)) {
        char lexema[MAX_LEXEMA];
        int i = 0;
        int ehReal = 0;
        lexema[i++] = (char)c;

        while (i < MAX_LEXEMA - 1 && isdigit(peek())) {
            lexema[i++] = (char)fgetc(fonte);
        }

        // numero real: [0-9]+\.[0-9]+  (precisa de digito depois do ponto)
        if (peek() == '.') {
            fgetc(fonte); // le o '.'
            if (isdigit(peek())) {
                ehReal = 1;
                lexema[i++] = '.';
                while (i < MAX_LEXEMA - 1 && isdigit(peek())) {
                    lexema[i++] = (char)fgetc(fonte);
                }
            } else {
                // nao e real (ex: 1..3 no vetor). O '.' ja foi lido, entao
                // guardo ele para ser o inicio do proximo token.
                pontoPendente = 1;
            }
        }
        lexema[i] = '\0';

        if (ehReal) {
            token.type = TOKEN_NUM_FLOAT;
            token.attribute.float_value = atof(lexema);
        } else {
            token.type = TOKEN_NUM_INT;
            token.attribute.int_value = atoi(lexema);
        }
        return token;
    }

    // TODO - Lexico-CadeiaDeTexto: a cadeia entre aspas sai como TOKEN_ID (so o campo textoEntreAspas a distingue) e vai para a tabela de simbolos como se fosse variavel, ocupando endereco (ex.: "Soma: " recebeu o endereco 3). Sem alterar a estrutura do token (o enunciado pede para mante-la), usar o campo textoEntreAspas que ja existe para nunca inserir cadeias na tabela de simbolos. Tratar tambem o nome do algoritmo.
    // Leitura de Strings entre Aspas "..."
    if (c == '"') {
        char lexema[MAX_LEXEMA];
        int i = 0;

        while ((c = fgetc(fonte)) != EOF && c != '"' && c != '\n') {
            if (i < MAX_LEXEMA - 1) {
                lexema[i++] = (char)c;
            }
        }

        if (c != '"') {
            erroLexico("Cadeia de texto nao fechada");
        }

        lexema[i] = '\0';
        token.type = TOKEN_ID;
        token.textoEntreAspas = true;
        // char type2[10]; 
        // strcpy(type2, "TOKEN_ID");
        token.attribute.table_index = inserirTabelaSimbolos(lexema);
        return token;
    }

    // Operador <- (Atribuição), <=, <>, <
    if (c == '<') {
        if (peek() == '-') {
            fgetc(fonte);
            // <- e o operador de atribuicao
            token.type = TOKEN_OP_ATRIBUTION;
            token.attribute.op_at = OP_AT;
            return token;
        }
        if (peek() == '=') {
            fgetc(fonte);
            token.type = TOKEN_OP_REL;
            token.attribute.op_rel = OP_LE;
            return token;
        }
        if (peek() == '>') {
            fgetc(fonte);
            token.type = TOKEN_OP_REL;
            token.attribute.op_rel = OP_DIF;
            return token;
        }
        token.type = TOKEN_OP_REL;
        token.attribute.op_rel= OP_LT;
        return token;
    }

    // Operadores >= e >
    if (c == '>') {
        if (peek() == '=') {
            fgetc(fonte);
            token.type = TOKEN_OP_REL;
            token.attribute.op_rel = OP_GE;
            return token;
        }
        token.type = TOKEN_OP_REL;
        token.attribute.op_rel = OP_GT;
        return token;
    }

    // Operador == (relatorio). O '=' simples tambem e aceito como igualdade.
    if (c == '=') {
        if (peek() == '=') {
            fgetc(fonte);
        }
        token.type = TOKEN_OP_REL;
        token.attribute.op_rel = OP_EQ;
        return token;
    }

    
    // delimitador '..' (limites do vetor: vetor[1..3])
    if (c == '.' && peek() == '.') {
        fgetc(fonte);
        token.type = TOKEN_DELIMITADORES;
        token.attribute.delimitadores = pontoPonto;
        return token;
    }

    // Operadores e Delimitadores em geral
    // o atributo guarda qual delimitador foi lido (enum Delimitadores)
    if (c == '(' || c == ')' || c == ',' || c == ':' || 
        c == '[' || c == ']' || c == ';')  {
        token.type = TOKEN_DELIMITADORES;
        switch (c) {
            case '(': token.attribute.delimitadores = abreParenteses;  break;
            case ')': token.attribute.delimitadores = fechaParenteses; break;
            case '[': token.attribute.delimitadores = abreColchetes;   break;
            case ']': token.attribute.delimitadores = fechaColchetes;  break;
            case ',': token.attribute.delimitadores = virgula;         break;
            case ':': token.attribute.delimitadores = doisPontos;      break;
            case ';': token.attribute.delimitadores = pontoVirgula;    break;
        }
        return token;
    }
    // operadores aritmeticos: o tipo e TOKEN_OP_ARIT e o operador fica no atributo
    else if( c == '+'){
        token.type = TOKEN_OP_ARIT;
        token.attribute.op_arit = OP_SUM;
        return token;
    }
    else if(c == '-'){
        token.type = TOKEN_OP_ARIT;
        token.attribute.op_arit = OP_MINUS;
        return token;
    }
    else if( c == '*'){
        token.type = TOKEN_OP_ARIT;
        token.attribute.op_arit = OP_MULT;
        return token;
    }
    else if(c == '/'){
        token.type = TOKEN_OP_ARIT;
        token.attribute.op_arit = OP_DIV;
        return token;
    }
    else if(c == '\\'){   // divisao inteira (aparece no teste CalculadoraBasica)
        token.type = TOKEN_OP_ARIT;
        token.attribute.op_arit = OP_DIV_INT;
        return token;
    }

    // qualquer outro caractere e erro lexico
    char seqInvalida[2] = { (char)c, '\0' };
    erroLexico(seqInvalida);
    return token;
}

/* 4. CLASSIFICAÇÃO E RETORNO DE TOKENS
 * [X] Criar a função que avalia o lexema recém-extraído e define seu tipo.
 * [X] Garantir que Palavras Reservadas da linguagem (algoritmo, var, inicio, se, enquanto, etc.) tenham prioridade de classificação sobre Identificadores comuns.
 * [X] Preencher e retornar a struct Token com o tipo, linha e atributo correspondente.
 */
TokenNome classificarPalavra(const char *lexema) {
    // E, OU, verdadeiro e falso tem tipo proprio de token
    if (strcmp(lexema, "E") == 0 || strcmp(lexema, "OU") == 0) return TOKEN_OP_LOG;
    if (strcmp(lexema, "verdadeiro") == 0 || strcmp(lexema, "falso") == 0) return TOKEN_BOOLEANO;

    // lista com todas as palavras reservadas do relatório da etapa 1
    static const char *reservadas[] = {
        "algoritmo", "var", "inicio", "fimalgoritmo",
        "caractere", "inteiro", "real", "logico",
        "leia", "escreva", "escreval",
        "se", "entao", "senao", "fimse",
        "para", "de", "ate", "passo", "faca", "fimpara",
        "enquanto", "fimenquanto",
        "vetor",
        "procedimento", "fimprocedimento",
        "funcao", "fimfuncao", "retorne",
        "MOD"
    };
    int total = (int)(sizeof(reservadas) / sizeof(reservadas[0]));

    // comparo o lexema com cada palavra da lista. se bater com alguma,
    // é reservada. isso já garante a prioridade que o item pede, porque
    // só cai em TOKEN_ID se não bateu com nenhuma reservada
    for (int i = 0; i < total; i++) {
        if (strcmp(lexema, reservadas[i]) == 0) {
            return TOKEN_KEYWORD;
        }
    }
    return TOKEN_ID;
}

// Tabela de simbolos: guarda cada identificador uma unica vez.
// Se o lexema ja esta na tabela, devolve o indice que ele ja tinha.
// #define MAX_SIMBOLOS 1000
// char tabelaSimbolos[MAX_SIMBOLOS][MAX_LEXEMA]; // texto de cada simbolo
// int linhaSimbolos[MAX_SIMBOLOS];               // linha da primeira ocorrencia
// int totalSimbolos = 0;
static int enderecoAtual = 0;
TNo *tabelaSimbolos = NULL;

//função auxiliar pro tipo do id na tabela de simbolos
const char* tokenParaString(TokenNome t) {
    switch (t) {
        case TOKEN_ID:         return "ID";
        case TOKEN_KEYWORD:    return "KW";
        case TOKEN_NUM_INT:    return "INT";
        case TOKEN_NUM_FLOAT:  return "REAL";
        // Adicione os outros casos (tokens) que você tiver no seu compilador
        default:               return "DESCONHECIDO";
    }
}
bool estaNaTabela(const char *lexema){
    TNo *atual = tabelaSimbolos;
    while(atual != NULL){
        if(strcmp(atual->ID, lexema)==0){
            return true; //tá na tabela
        }
        atual = atual->prox;
    }
    return false;
}

// TODO - Semantico-EnderecoVariavel (prioridade): enderecoAtual e incrementado para qualquer lexema inserido (inclusive nome do algoritmo e textos). O enunciado define o endereco como a ordem de declaracao das variaveis (primeira = 0, segunda = 1...); so variaveis declaradas devem receber endereco, o que tambem define o n do AMEM n.
TNo* inserirTabelaSimbolos(const char *lexema) {
    TNo *atual = tabelaSimbolos;
    while(atual != NULL){
        if(strcmp(atual->ID, lexema)==0){
            return atual;
        }
        atual = atual->prox;
    }
    TNo *novoNo = (TNo*) malloc(sizeof(TNo));
    if (novoNo == NULL) {
        fprintf(stderr, "Erro: falha na alocação de memória para a tabela de símbolos\n");
        exit(1);
    }
    strncpy(novoNo->ID, lexema, sizeof(novoNo->ID) - 1);
    novoNo->ID[sizeof(novoNo->ID) - 1] = '\0';
    novoNo->endereco = -1; // Ainda nao tem endereco de variavel 
    strncpy(novoNo->tipo, tokenParaString(classificarPalavra(lexema)), sizeof(novoNo->tipo) - 1);
    novoNo->tipo[sizeof(novoNo->tipo) - 1] = '\0';

    strcpy(novoNo->tipoSemantico, "INDEFINIDO");
    novoNo->declarada = false;
    novoNo->ehFuncao = false;
    novoNo->ehProcedimento = false;
    novoNo->qtdParametros = 0;
    novoNo->rotuloMepa = 0; 
    novoNo->usada = false;
    novoNo->linhaDeclaracao = 0;

    novoNo->prox = NULL;    
    if (tabelaSimbolos == NULL) {
        // Se a tabela estiver vazia, o novo nó se torna o primeiro
        tabelaSimbolos = novoNo;
    } else {
        // Se já existem elementos, percorre até encontrar o último
        //▪ Todo nome de variável deve ser previamente declarado antes de ser utilizado no corpo do código; 
        TNo *atual = tabelaSimbolos;
        while (atual->prox != NULL) {
            atual = atual->prox;
        }
        // O último elemento agora aponta para o novo nó
        atual->prox = novoNo;
    }
    return novoNo;
}

void imprimirTabelaSimbolos(FILE *saida) {
    printf("\n=== TABELA DE SIMBOLOS ===\n");
    if (saida != NULL) fprintf(saida, "\n=== TABELA DE SIMBOLOS ===\n");

    TNo *atual = tabelaSimbolos;
    int i = 0;
    while(atual != NULL){
        printf("Linha: %d |  ID: %s |  Endereço: %d | Tipo: %s\n", i, atual->ID, atual->endereco, atual->tipo);
        if (saida != NULL) {
            fprintf(saida, "Linha: %d | ID: %s |  Endereço: %d |  Tipo: %s\n", i, atual->ID, atual->endereco, atual->tipo);
        }

        atual = atual->prox;
        i++;
    }
}

void registrarIdsParaDeclaracao(Token token, const char *nome) {
    if (qtdIdsDeclaracao < MAX_VAR_DECL) {
        token.attribute.table_index->linhaDeclaracao = token.line;
        strcpy(bufferIdsDeclaracao[qtdIdsDeclaracao++], nome);
    }
}

// TODO - Organizacao da analise: conferir no enunciado se as etapas devem ser separadas. A professora observou que as verificacoes semanticas ocorrem durante a analise sintatica.
void aplicarTipoNasVariaveisDeclaradas(const char *tipo) {
    for (int i = 0; i < qtdIdsDeclaracao; i++) {
        TNo *noAtual = tabelaSimbolos;
        while (noAtual != NULL) {
            if (strcmp(noAtual->ID, bufferIdsDeclaracao[i]) == 0) {
                if (noAtual->declarada) {
                    char msg[100];
                    sprintf(msg, "Variavel '%s' ja foi declarada.", noAtual->ID);
                    erroSemantico(msg);
                }
                strcpy(noAtual->tipoSemantico, tipo);
                noAtual->declarada = true;
                break;
            }
            noAtual = noAtual->prox;
        }
    }
    qtdIdsDeclaracao = 0; 
}

// TODO [x] - Semantico-VariavelNaoUsada-z (prioridade): distinguir variavel declarada e nunca usada de variavel nao declarada. Registrar usos e verificar as declaracoes ao concluir a analise. O diagnostico deve identificar z como declarada e nao utilizada.
void verificarVariavelDeclarada(const char *nome) {
    TNo *noAtual = tabelaSimbolos;
    while (noAtual != NULL) {
        if (strcmp(noAtual->ID, nome) == 0) {
            if (!noAtual->declarada) {
                char msg[120];
                sprintf(msg, "Variavel '%s' nao declarada no bloco var.", nome);
                erroSemantico(msg);
            }
            return;
        }
        noAtual = noAtual->prox;
    }
}

/* 5. FORMATAÇÃO E ARQUIVO DE SAÍDA
 * [X] Formatar a string de saída no padrão exigido: Número da Linha do Átomo# NomeToken | Atributo
 * [X] Imprimir cada token no terminal (stdout) à medida que são reconhecidos.
 * [X] Gravar a mesma saída formatada em um arquivo de texto de log.
 */

void registrar_token(Token t, FILE *arquivo_log) {
    const char *nome_tipo;

    switch (t.type) {
        case TOKEN_KEYWORD: nome_tipo = "PALAVRA_RESERVADA"; break;
        case TOKEN_ID:      nome_tipo = "IDENTIFICADOR";     break;
        case TOKEN_NUM_INT: nome_tipo = "NUMERO";            break;
        default:            nome_tipo = "DESCONHECIDO";      break;
    }

    printf("Número da Linha# %d | %s\n", t.line, nome_tipo);

    if (arquivo_log != NULL) {
        fprintf(arquivo_log, "Número da Linha# %d | %s\n", t.line, nome_tipo);
    }
}


/* 6. TRATAMENTO DE ERROS LÉXICOS
 * [X] Interceptar qualquer caractere lido que não pertença ao alfabeto/regras da linguagem MiniVisualg.
 * [X] Exibir a mensagem exata "ERRO LÉXICO", informando a linha e a sequência incorreta (falta acentuar certinho e formatar igual o item 5 pede).
 * [X] Abortar imediatamente a execução do programa (exit) após a identificação do erro.
 */
void erroLexico(const char *sequencia) {
    fprintf(stderr, "ERRO LEXICO na linha %d: \"%s\"\n", linhaAtual, sequencia);
    fecharAnalisador();
    exit(1);
}



/* TODO LIST - ETAPA 3: ANALISADOR SINTATICO (MINIVISUALG)*/

/* 1. INTEGRACAO COM O ANALISADOR LEXICO
[X] Criar a variavel/estrutura que guarda o "token atual" (o lookahead do parser).
[X] Implementar a funcao nextToken() do lado do sintatico, que chama obterToken() do lexico e atualiza o token atual
[X] Antes de comecar a analise, chamar nextToken() uma vez para carregar o primeiro token do arquivo.
*/
//TOKEN ATUAL
Token tokenAtual;
//OBTEM O TOKEN DE FATO
Token obterToken(void) {
    return proximoToken();
}
// codigo impresso para operadores aritmeticos e delimitadores (o mesmo que o relatorio mostra: codigo ASCII)
int codigoOperadorDelimitador(Token t) {
    if (t.type == TOKEN_OP_ARIT) {
        switch (t.attribute.op_arit) {
            case OP_SUM:     return '+';
            case OP_MINUS:   return '-';
            case OP_DIV:     return '/';
            case OP_MULT:    return '*';
            case OP_DIV_INT: return '\\';
        }
    } else {
        switch (t.attribute.delimitadores) {
            case abreParenteses:  return '(';
            case fechaParenteses: return ')';
            case abreColchetes:   return '[';
            case fechaColchetes:  return ']';
            case aspas:           return '"';
            case virgula:         return ',';
            case doisPontos:      return ':';
            case pontoVirgula:    return ';';
            case pontoPonto:      return '.';
        }
    }
    return 0;
}

// imprime o token no formato dos testes do relatorio (linha# NOME | atributo)
void imprimirToken(Token t, FILE *saida) {
    if (t.type == TOKEN_EOF) return;

    char buffer[256];

    switch (t.type) {
        case TOKEN_ID:
            sprintf(buffer, "%d# IDENTIFICADOR | %s", t.line, t.attribute.table_index->ID);
            break;
        case TOKEN_KEYWORD:
            sprintf(buffer, "%d# PALAVRA_RESERVADA | %d", t.line, contadorKeyword);
            break;
        case TOKEN_NUM_INT:
            sprintf(buffer, "%d# NUM_INTEIRO | %d", t.line, t.attribute.int_value);
            break;
        case TOKEN_NUM_FLOAT:
            sprintf(buffer, "%d# NUM_REAL | %.2f", t.line, t.attribute.float_value);
            break;
        case TOKEN_OP_REL:
            sprintf(buffer, "%d# OPERADOR_DELIMITADOR | %d", t.line, t.attribute.op_rel);
            break;
        case TOKEN_OP_ATRIBUTION:
            sprintf(buffer, "%d# OPERADOR_DELIMITADOR | 5", t.line);
            break;
        case TOKEN_OP_ARIT:
        case TOKEN_DELIMITADORES:
            sprintf(buffer, "%d# OPERADOR_DELIMITADOR | %d", t.line, codigoOperadorDelimitador(t));
            break;
        case TOKEN_OP_LOG:      // E, OU e verdadeiro/falso sao palavras reservadas (secao 1.1)
        case TOKEN_BOOLEANO:
            sprintf(buffer, "%d# PALAVRA_RESERVADA | %d", t.line, contadorKeyword);
            break;
        default:
            sprintf(buffer, "%d# DESCONHECIDO | 0", t.line);
            break;
    }

    // Imprime no terminal
    printf("%s\n", buffer);

    // Escreve no ficheiro .lex se estiver aberto
    if (saida != NULL) {
        fprintf(saida, "%s\n", buffer);
    }
}

//PEGA O PROXIMO TOKEN
void nextToken(void) {
    tokenAtual = obterToken();
    if (tokenAtual.type == TOKEN_KEYWORD) {
        contadorKeyword++;
    }
    imprimirToken(tokenAtual, arquivoSaida);
}

/*
2. FUNCOES AUXILIARES DE APOIO AO PARSER
[X] Criar uma funcao que confere se o token atual e do tipo esperado e, se for, avanca para o proximo (senao, aciona o erro sintatico).
[X] Criar uma funcao que confere se o token atual e uma palavra reservada especifica (ex: "se", "enquanto", "fimalgoritmo").
[X] Criar uma funcao que confere se o token atual e um delimitador ou operador especifico (ex: '(', ')', ':', ',').
*/
//OLHA SE É O TOKEN ATUAL É O TIPO ESPERADO
static void registrarUsoDeVariavel(void) {
    if (tokenAtual.type == TOKEN_ID && !tokenAtual.textoEntreAspas) {
        tokenAtual.attribute.table_index->usada = true;
    }
}

int casaToken(TokenNome tipoEsperado){
    if (tokenAtual.type == tipoEsperado){
        nextToken();
        return 1;
    } else {
        char msg[50];
        sprintf(msg, "token do tipo %d", tipoEsperado);
        erroSintatico("NÃO É O TIPO ESPERADO");
        return 0;
    }
}
//VERIFICA SE O TOKEN ATUAL É UMA DAS PALAVRAS RESERVADAS MAPEADAS NA ETAPA 1
int checarPalavraReservada(){
    if(tokenAtual.type == TOKEN_KEYWORD){//SE FOR UMA PALAVRA DO TIPO PALAVRA RESERVADA
        nextToken();//PEGA O PROXIMO TOKEN
        return 1;
    }
    erroSintatico("Não palavra reservada");
    return 0; // CASO CONTRARIO, RETONA
}

// exige uma palavra reservada especifica (ex: "algoritmo", "inicio")
// e avanca. Se nao for ela, da erro sintatico.
void consumirKeyword(const char *palavra) {
    if (tokenAtual.type == TOKEN_KEYWORD && strcmp(lexemaAtual, palavra) == 0) {
        nextToken();
    } else {
        char msg[100];
        sprintf(msg, "Esperado '%s'.", palavra);
        erroSintatico(msg);
    }
}

//VERIFICA SE O TOKEN ATUAL É UM DELIMITADOR OU OPERADOR ESPECIFICO
int checarDelimitadorOperador(Delimitadores delimitador) {
    if (tokenAtual.type == TOKEN_DELIMITADORES && tokenAtual.attribute.delimitadores == delimitador) {
        nextToken();
        return 1;
    }
    return 0;
}

/*
6. IMPLEMENTACAO DA GRAMATICA - EXPRESSOES
Expressao: id operacoes id
Operacoes: operacaoAritmetica | operacaoRelacional | operacaoLogica
Operação Aritmética: + | - | * | /
Operação Relacional: < | <= | == | > | >= | <>
Atribuição:  id '<-' (inteiro | float | caractere | logico)
Operações Lógicas: E | OU
*/

//Operação Aritmética: + | - | * | /
// TODO - Semantico-DivisaoInteira: o operador "\" (divisao inteira) e "/" (divisao real) sao reconhecidos, mas nao ha tratamento distinto. Definir qual instrucao MEPA gerar para cada um (DIVI so cobre inteiros) e qual o tipo do resultado.
void operacaoAritmetica(){
    if (tokenAtual.type == TOKEN_OP_ARIT) {
        nextToken();
    } else {
        erroSintatico("Operador aritmetico (+, -, *, /) esperado.");
    }
}
//Operação Relacional: < | <= | == | > | >= | <>
void operacaoRelacional(){
    if (tokenAtual.type == TOKEN_OP_REL) {
        nextToken();
    } else {
        erroSintatico("Operador relacional esperado.");
    }
}
//Atribuição:  id '<-' (inteiro | float | caractere | logico)
void operacaoAtribuicao(){
    // Reconhece o identificador 'id'
    casaToken(TOKEN_ID);

    // Reconhece o operador de atribuição '<-'
    if (tokenAtual.type == TOKEN_OP_ATRIBUTION) {
        nextToken();
    } else {
        erroSintatico("Operador de atribuicao '<-' esperado.");
    }

    // Aceita um valor literal: inteiro, float, caractere (ID) ou booleano
    if (tokenAtual.type == TOKEN_NUM_INT) {
        casaToken(TOKEN_NUM_INT);
    } else if (tokenAtual.type == TOKEN_NUM_FLOAT) {
        casaToken(TOKEN_NUM_FLOAT);
    } else if (tokenAtual.type == TOKEN_BOOLEANO) {
        casaToken(TOKEN_BOOLEANO);
    } else if (tokenAtual.type == TOKEN_ID) { // Para representar 'caractere' ou ID
        casaToken(TOKEN_ID);
    } else {
        erroSintatico("Valor invalido para atribuicao.");
    }
}
//Operações Lógicas: E | OU
void operacaoLogico(){
    if (tokenAtual.type == TOKEN_OP_LOG) {
        nextToken();
    } else {
        erroSintatico("Operador logico esperado.");
    }
}
//Operacoes: operacaoAritmetica | operacaoRelacional | operacaoLogica
// tambem aceita MOD (a regra do se usa 'MOD')
// TODO - CodigoMepa-Operacoes (prioridade): nenhuma instrucao e emitida para operadores. Mapear apos gerar os dois operandos: + SOMA, - SUBT, * MULT, / DIVI, MOD MODI(ou equivalente), E CONJ, OU DISJ, < CMME, <= CMEG, == CMIG, > CMMA, >= CMAG, <> CMDG. O unario "-" deve gerar INVR.
void operacoes(){
   if (tokenAtual.type == TOKEN_OP_ARIT) {
        operacaoAritmetica();
    } else if (tokenAtual.type == TOKEN_OP_REL) {
        operacaoRelacional();
    } else if (tokenAtual.type == TOKEN_OP_LOG) {
        operacaoLogico();
    } else if (tokenAtual.type == TOKEN_KEYWORD && strcmp(lexemaAtual, "MOD") == 0) {
        nextToken();
    } else {
        erroSintatico("Operacao invalida. Esperado operador aritmetico, relacional ou logico.");
    }
}

// o token atual e um operador (inclui MOD)?
int ehOperador() {
    return tokenAtual.type == TOKEN_OP_ARIT ||
           tokenAtual.type == TOKEN_OP_REL  ||
           tokenAtual.type == TOKEN_OP_LOG  ||
           (tokenAtual.type == TOKEN_KEYWORD && strcmp(lexemaAtual, "MOD") == 0);
}

// chamada: '(' (expressao (',' expressao)*)? ')'   (o id ja foi consumido)
// TODO - Semantico-QuantidadeParametros: a professora nao conseguiu testar. Verificar se a quantidade de argumentos da chamada corresponde a declaracao da rotina.
// TODO - Semantico-TipoArgumentos: alem da quantidade (TODO acima), o enunciado exige que o TIPO dos argumentos seja compativel com o dos parametros declarados da rotina. Comparar cada expressao() da chamada com o tipo do parametro correspondente.

static void verificarQuantidadeArgumentos(TNo *rotina, int recebidos) {
    if (recebidos != rotina->qtdParametros) {
        char mensagem[160];
        snprintf(mensagem, sizeof(mensagem),
                 "Rotina '%s' espera %d argumento(s), mas recebeu %d.",
                 rotina->ID, rotina->qtdParametros, recebidos);
        erroSemantico(mensagem);
    }
}


void chamadaResto(TNo *rotina) {
    int recebidos = 0;

    if (!ehDelimitador(abreParenteses)) {
        erroSintatico("Esperado '(' na chamada.");
    }
    nextToken(); // consome '('

    if (rotina->ehFuncao && rotina->rotuloMepa > 0) {
        geradorCodigoIntermediario("AMEM", "1"); // reserva espaço para o resultado
    }

    if (!ehDelimitador(fechaParenteses)) {
        expressao();
        recebidos++;

        while (ehDelimitador(virgula)) {
            nextToken(); // consome ','
            expressao();
            recebidos++;
        }
    }

    if (!ehDelimitador(fechaParenteses)) {
        erroSintatico("Esperado ')' ao fechar chamada.");
    }

    verificarQuantidadeArgumentos(rotina, recebidos);

    if (rotina->ehFuncao && rotina->rotuloMepa > 0) {
        char argumento[32];
        int nivelChamador = funcaoAtualMepa == NULL ? 0 : 1;

        snprintf(argumento, sizeof(argumento), "R%d, %d",
                 rotina->rotuloMepa, nivelChamador);
        geradorCodigoIntermediario("CHPR", argumento);
    }

    nextToken(); // consome ')'
}

// operando: id | inteiro | real | booleano | '-' operando | '(' expressao ')'
// (antes so aceitava id, o que rejeitava "se (x > 0)", "para i de 1 ate 10", "x <- 5")
// TODO - CodigoMepa-Operando (prioridade): nenhum operando gera codigo. Constante inteira/real: CRCT valor; booleano: CRCT 1 (verdadeiro) ou CRCT 0 (falso); variavel: CRVL da variavel (o enunciado diz que as variaveis sao referenciadas pelos seus nomes; ver CodigoMepa-Formato sobre o formato aceito pela VM); chamada de funcao: CHPR apos empilhar argumentos; cadeia de texto: definir como sera impressa (o MEPA basico nao tem string).
// TODO - Semantico-ProcedimentoEmExpressao: o enunciado proibe procedimento dentro de expressoes. No ramo id(args) abaixo, se o id chamado for procedimento (ehProcedimento == true) emitir erro semantico. Ao fazer isso, rever variavel(): ela dispensa a checagem de declaracao para qualquer nome de procedimento, inclusive sem parenteses.
// TODO - Semantico-TipoOperando: operando() nao informa o tipo do que leu. Devolver o tipo (inteiro, real, caractere, logico) para a expressao poder conferir compatibilidade.

static bool tipoNumerico(const char *tipo) {
    return strcmp(tipo, "inteiro") == 0 || strcmp(tipo, "real") == 0;
}

static void erroOperacaoNaLinha(int linha, const char *mensagem) {
    fprintf(stderr, "ERRO SEMÂNTICO na linha %d: %s\n", linha, mensagem);
    fecharAnalisador();
    exit(1);
}

const char *operando(void) {
    if (tokenAtual.type == TOKEN_OP_ARIT &&
        tokenAtual.attribute.op_arit == OP_MINUS) {
        int linha = tokenAtual.line;
        nextToken(); // consome o sinal de menos

        const char *tipo = operando();
        if (!tipoNumerico(tipo)) {
            erroOperacaoNaLinha(linha, "O sinal de menos exige um operando numerico.");
        }
        return tipo;
    }

    if (ehDelimitador(abreParenteses)) {
        nextToken(); // consome '('
        const char *tipo = expressao();

        if (!ehDelimitador(fechaParenteses)) {
            erroSintatico("Esperado ')' ao fechar expressao.");
        }
        nextToken(); // consome ')'
        return tipo;
    }

    if (tokenAtual.type == TOKEN_ID) {
        TNo *simbolo = tokenAtual.attribute.table_index;
        bool ehTexto = tokenAtual.textoEntreAspas;

        registrarUsoDeVariavel();
        variavel();

        if (ehTexto) {
            return "caractere";
        }

        if (ehDelimitador(abreParenteses)) {
            chamadaResto(simbolo);
        } else if (!gerarCargaParametro(simbolo) && simbolo->endereco >= 0) {
            char argumento[32];
            snprintf(argumento, sizeof(argumento), "0, %d", simbolo->endereco);
            geradorCodigoIntermediario("CRVL", argumento);
        }

        return simbolo->tipoSemantico;
    }

    if (tokenAtual.type == TOKEN_NUM_INT) {
        char argumento[32];
        snprintf(argumento, sizeof(argumento), "%d",
        tokenAtual.attribute.int_value);
        geradorCodigoIntermediario("CRCT", argumento);
        nextToken();
        return "inteiro";
    }

    if (tokenAtual.type == TOKEN_NUM_FLOAT) {
        nextToken();
        return "real";
    }

    if (tokenAtual.type == TOKEN_BOOLEANO) {
        geradorCodigoIntermediario("CRCT",
            tokenAtual.attribute.booleano == TRUE ? "1" : "0");
        nextToken();
        return "logico";
    }

    erroSintatico("Operando esperado (id, numero ou booleano).");
    return ""; // erroSintatico encerra a compilacao
}

//Expressao: operando (operacoes operando)*
// versao mais geral que "id operacoes id" do relatorio: aceita um operando sozinho
// (escreva(x), x <- 5) e tambem varias operacoes seguidas (a + b * c)
// TODO - Expressao-Precedencia (prioridade): o laco avalia da esquerda para a direita sem precedencia, entao a + b * 2 vira (a + b) * 2. Implementar niveis (ou > e > relacionais > + - > * / MOD > unario) para a geracao de codigo MEPA sair correta.
// TODO [X] - Semantico-TipoExpressao: verificar compatibilidade de tipos nos operadores (aritmeticos so com inteiro/real; E/OU so com logico; relacionais devolvem logico) e reportar com erroSemantico informando a linha.

// Operadores com prioridade maior sao analisados primeiro
static int prioridadeAtual(void) {
    if (tokenAtual.type == TOKEN_OP_LOG) {
        return tokenAtual.attribute.op_log == OP_OU ? 1 : 2;
    }
    if (tokenAtual.type == TOKEN_OP_REL) {
        return 3;
    }
    if (tokenAtual.type == TOKEN_OP_ARIT) {
        OpAritType op = tokenAtual.attribute.op_arit;
        return (op == OP_SUM || op == OP_MINUS) ? 4 : 5;
    }
    if (tokenAtual.type == TOKEN_KEYWORD && strcmp(lexemaAtual, "MOD") == 0) {
        return 5;
    }
    return 0;
}

static const char *expressaoComPrioridade(int minima) {
    const char *esquerdo = operando();
    int prioridade;

    while ((prioridade = prioridadeAtual()) >= minima) {
        Token operador = tokenAtual;
        operacoes(); // consome o operador
        const char *direito = expressaoComPrioridade(prioridade + 1);

        if (operador.type == TOKEN_OP_LOG) {
            if (strcmp(esquerdo, "logico") != 0 || strcmp(direito, "logico") != 0) {
                erroOperacaoNaLinha(operador.line, "E e OU exigem operandos logicos.");
            }
            esquerdo = "logico";
        } else if (operador.type == TOKEN_OP_REL) {
            if (strcmp(esquerdo, direito) != 0 &&
                !(tipoNumerico(esquerdo) && tipoNumerico(direito))) {
                erroOperacaoNaLinha(operador.line, "Comparacao entre tipos incompativeis.");
            }
            esquerdo = "logico";
        } else {
            if (!tipoNumerico(esquerdo) || !tipoNumerico(direito)) {
                char mensagem[160];
                snprintf(mensagem, sizeof(mensagem),
                         "Operacao aritmetica entre '%s' e '%s'.",
                         esquerdo, direito);
                erroOperacaoNaLinha(operador.line, mensagem);
            }

            // Emite a instrucao depois de empilhar os dois operandos inteiros
            if (operador.type == TOKEN_OP_ARIT &&
                strcmp(esquerdo, "inteiro") == 0 &&
                strcmp(direito, "inteiro") == 0) {
                switch (operador.attribute.op_arit) {
                    case OP_SUM:
                        geradorCodigoIntermediario("SOMA", NULL);
                        break;
                    case OP_MINUS:
                        geradorCodigoIntermediario("SUBT", NULL);
                        break;
                    case OP_MULT:
                        geradorCodigoIntermediario("MULT", NULL);
                        break;
                    default:
                        break;
                }
            }

            if (operador.type == TOKEN_KEYWORD ||
                operador.attribute.op_arit == OP_DIV_INT) {
                if (strcmp(esquerdo, "inteiro") != 0 || strcmp(direito, "inteiro") != 0) {
                    erroOperacaoNaLinha(operador.line, "MOD e divisao inteira exigem inteiros.");
                }
                esquerdo = "inteiro";
            } else if (operador.attribute.op_arit == OP_DIV ||
                       strcmp(esquerdo, "real") == 0 || strcmp(direito, "real") == 0) {
                esquerdo = "real";
            } else {
                esquerdo = "inteiro";
            }
        }
    }
    return esquerdo;
}

const char *expressao(void) {
    return expressaoComPrioridade(1);
}

// Operando de condicao do relatorio: (id | inteiro | real)
void operandoSimples() {
    char argumento[32];

    if (tokenAtual.type == TOKEN_ID) {
        TNo *simbolo = tokenAtual.attribute.table_index;
        registrarUsoDeVariavel();
        verificarVariavelDeclarada(lexemaAtual); // Validação Semântica

        if (simbolo->endereco >= 0) {
            snprintf(argumento, sizeof(argumento), "0, %d", simbolo->endereco);
            geradorCodigoIntermediario("CRVL", argumento);
        }
        nextToken();
    } else if (tokenAtual.type == TOKEN_NUM_INT) {
        snprintf(argumento, sizeof(argumento), "%d", tokenAtual.attribute.int_value);
        geradorCodigoIntermediario("CRCT", argumento);
        nextToken();
    } else if (tokenAtual.type == TOKEN_BOOLEANO) {
        geradorCodigoIntermediario("CRCT",
            tokenAtual.attribute.booleano == TRUE ? "1" : "0");
        nextToken();
    } else if (tokenAtual.type == TOKEN_NUM_FLOAT) {
        nextToken();
    } else {
        erroSintatico("Esperado identificador, inteiro, real ou booleano.");
    }
}

// TODO - CodigoMepa-CondicaoSe (prioridade): condicaoSe consome os operandos e o operador sem emitir nada. Emitir CRVL/CRCT do primeiro operando, CRVL/CRCT do segundo e a instrucao de comparacao (CMME, CMEG, CMIG, CMMA, CMAG, CMDG) antes do DSVF que o condicional() gera, senao o DSVF desvia sem condicao na pilha.
// Condicional: se ( (id|inteiro|real) (operadorRelacional | 'MOD') (id|inteiro|real) ) ...
void condicaoSe() {
    const char *instrucao = NULL;

    operandoSimples();

    if (tokenAtual.type == TOKEN_OP_REL) {
        switch (tokenAtual.attribute.op_rel) {
            case OP_LT:  instrucao = "CMME"; break;
            case OP_LE:  instrucao = "CMEG"; break;
            case OP_EQ:  instrucao = "CMIG"; break;
            case OP_GT:  instrucao = "CMMA"; break;
            case OP_GE:  instrucao = "CMAG"; break;
            case OP_DIF: instrucao = "CMDG"; break;
        }
        nextToken();
    } else if (tokenAtual.type == TOKEN_KEYWORD && strcmp(lexemaAtual, "MOD") == 0) {
        nextToken();
    } else {
        erroSintatico("Esperado operador relacional ou 'MOD'.");
    }

    operandoSimples();

    if (instrucao != NULL) {
        geradorCodigoIntermediario(instrucao, NULL);
    }
}

// Repeticao_enquanto: enquanto ( id operadorRelacional inteiro ) ...
// TODO - CodigoMepa-CondicaoEnquanto (prioridade): mesma falta da condicaoSe; emitir CRVL do id, CRCT do inteiro e a comparacao antes do DSVF de repeticaoEnquanto().
// TODO - Semantico-CondicaoEnquanto: casaToken(TOKEN_ID) aqui nao chama verificarVariavelDeclarada nem registrarUsoDeVariavel, entao um id nao declarado na condicao passa e a variavel pode ser reportada como "declarada e nao utilizada". Tambem avaliar se a condicao deve aceitar expressao completa, nao so id op inteiro.
void condicaoEnquanto() {
    if (tokenAtual.type != TOKEN_ID || tokenAtual.textoEntreAspas) {
        erroSintatico("Esperada uma variavel na condicao do 'enquanto'.");
    }
    operandoSimples(); // carrega o valor da variavel

    if (tokenAtual.type != TOKEN_OP_REL) {
        erroSintatico("Esperado operador relacional no 'enquanto'.");
    }

    const char *instrucao = NULL;
    switch (tokenAtual.attribute.op_rel) {
        case OP_LT:  instrucao = "CMME"; break;
        case OP_LE:  instrucao = "CMEG"; break;
        case OP_EQ:  instrucao = "CMIG"; break;
        case OP_GT:  instrucao = "CMMA"; break;
        case OP_GE:  instrucao = "CMAG"; break;
        case OP_DIF: instrucao = "CMDG"; break;
    }
    operacaoRelacional(); // consome o operador

    if (tokenAtual.type != TOKEN_NUM_INT) {
        erroSintatico("Esperado um inteiro na condicao do 'enquanto'.");
    }
    operandoSimples(); // empilha o limite inteiro
    geradorCodigoIntermediario(instrucao, NULL);
}

/*
 * 5. IMPLEMENTAÇÃO DA GRAMÁTICA - COMANDOS
 */

// Função auxiliar para verificar se o token atual é um delimitador específico
int ehDelimitador(Delimitadores d) {
    return (tokenAtual.type == TOKEN_DELIMITADORES && tokenAtual.attribute.delimitadores == d);
}

// [X] variavel -> id ('[' expressao ']')?
// TODO - CodigoMepa-Vetor: acesso a vetor (v[i]) nao gera codigo. Para leitura usar CRVL/CRVI e para escrita ARMI, calculando o indice a partir do limite inferior do vetor; declarar o espaco com AMEM (limite superior - inferior + 1). Verificar tambem se o id usado com [ ] foi declarado como vetor.
void variavel() {
    char nomeVar[MAX_LEXEMA];
    int ehTextoEntreAspas = tokenAtual.textoEntreAspas;
    strcpy(nomeVar, lexemaAtual); // Guarda o identificador atual

    // Guarda o símbolo antes de avançar para o próximo token
    TNo *simbolo = tokenAtual.attribute.table_index;
    casaToken(TOKEN_ID);

    // Verifica a declaração quando o identificador é usado como variável
    // Nome de funcao so dispensa declaracao em chamada id(...); nome de procedimento tambem
    // pode ser chamado sem parenteses (procedimento sem parametros).
    if (!ehTextoEntreAspas &&
        !simbolo->ehProcedimento &&
        !(simbolo->ehFuncao && ehDelimitador(abreParenteses))) {
        verificarVariavelDeclarada(nomeVar); // Validação Semântica
    }

    if (ehDelimitador(abreColchetes)) {
        nextToken(); // consome '['
        expressao();
        if (ehDelimitador(fechaColchetes)) {
            nextToken(); // consome ']'
        } else {
            erroSintatico("Esperado ']' apos indice do vetor.");
        }
    }
}

// [X] atribuicao -> variavel '<-' expressao
// TODO - Semantico-TipoAtribuicao (prioridade): o enunciado exige tipos compativeis em uma mesma expressao; tratar a atribuicao como caso dessa regra. Hoje nao ha checagem de tipo (a: inteiro recebe "texto" sem erro). Comparar o tipo da expressao com tipoSemantico da variavel (inteiro recebe inteiro; real aceita inteiro/real; caractere; logico) e usar erroSemantico em caso de incompatibilidade.
// TODO - CodigoMepa-Atribuicao (prioridade): o ARMZ ja sai com o NOME da variavel (ARMZ a), como pede o enunciado, mas o valor da expressao ainda nao e empilhado antes (ver CodigoMepa-Operando). O InterprMEPA-2.0 do zip rejeitou esse formato com syntax error (ele espera ARMZ 0, 1): confirmar o formato aceito (ver CodigoMepa-Formato). Em atribuicao a elemento de vetor usar ARMI.
void atribuicao(TNo *destino) {
    if (tokenAtual.type == TOKEN_OP_ATRIBUTION) {
        nextToken(); // consome '<-'
    } else {
        erroSintatico("Operador de atribuicao '<-' esperado.");
    }

    expressao();

    // Armazena o valor no endereco da variavel global
    if (destino->endereco >= 0) {
        char argumento[32];
        snprintf(argumento, sizeof(argumento), "0, %d", destino->endereco);
        geradorCodigoIntermediario("ARMZ", argumento);
    }
}

// [X] leitura -> leia '(' variavel ')'
// TODO - CodigoMepa-Leitura: LEIT e ARMZ estao corretos na ordem, mas o ARMZ usa o nome da variavel (ver CodigoMepa-Formato sobre nome x endereco). Conferir tambem se leia aceita elemento de vetor e se o tipo lido bate com o tipo declarado.
void leitura() {
    if (tokenAtual.type != TOKEN_KEYWORD || strcmp(lexemaAtual, "leia") != 0) {
        erroSintatico("Esperado 'leia'.");
    }
    nextToken(); // consome 'leia'

    if (!ehDelimitador(abreParenteses)) {
        erroSintatico("Esperado '(' apos 'leia'.");
    }
    nextToken(); // consome '('

    if (tokenAtual.type != TOKEN_ID || tokenAtual.textoEntreAspas) {
        erroSintatico("Esperada uma variavel em 'leia'.");
    }

    verificarVariavelDeclarada(lexemaAtual);
    TNo *destino = tokenAtual.attribute.table_index;
    casaToken(TOKEN_ID); // consome o identificador

    if (!ehDelimitador(fechaParenteses)) {
        erroSintatico("Esperado ')' apos variavel em 'leia'.");
    }
    nextToken(); // consome ')'

    // Le o valor e armazena no endereco da variavel global
    if (destino->endereco >= 0) {
        char argumento[32];
        snprintf(argumento, sizeof(argumento), "0, %d", destino->endereco);
        geradorCodigoIntermediario("LEIT", NULL);
        geradorCodigoIntermediario("ARMZ", argumento);
    }
}

// [X] escrita -> (escreva | escreval) '(' expressao (',' expressao)* ')'
// TODO - CodigoMepa-Escrita (prioridade): o IMPR e emitido sem antes empilhar o valor (expressao() nao gera CRVL/CRCT). Alem disso, escreva e escreval sao tratados igual; decidir como representar a quebra de linha do escreval no MEPA e como imprimir cadeias de texto.
void escrita() {
    if (tokenAtual.type == TOKEN_KEYWORD &&
        (strcmp(lexemaAtual, "escreva") == 0 ||
         strcmp(lexemaAtual, "escreval") == 0)) {
        nextToken(); // consome 'escreva' ou 'escreval'
    } else {
        erroSintatico("Esperado 'escreva' ou 'escreval'.");
    }

    if (ehDelimitador(abreParenteses)) {
        nextToken(); // consome '('
    } else {
        erroSintatico("Esperado '(' em comando de escrita.");
    }

    do {
        bool ehTexto = tokenAtual.textoEntreAspas;
        expressao();

        // Gera IMPR para os valores que o interpretador pode imprimir
        if (!ehTexto) {
            geradorCodigoIntermediario("IMPR", NULL);
        }

        if (!ehDelimitador(virgula)) {
            break;
        }
        nextToken(); // consome ','
    } while (true);

    if (ehDelimitador(fechaParenteses)) {
        nextToken(); // consome ')'
    } else {
        erroSintatico("Esperado ')' ao fechar comando de escrita.");
    }
}

// [X] condicional -> se '(' expressao ')' entao comando* (senao comando*)? fimse
// TODO - CodigoMepa-Rotulos: os rotulos saem como "R1" em linha propria; no MEPA devem ser "R1: NADA" (ver MEPA5). Ajustar na geracao do ponto de desvio (R1 apos o entao/senao, R2 ao final do se). Conferir o caso sem "senao" (so DSVF R1 e R1: NADA).
void condicional() {
    int r1 = proximo_rotulo();
    int r2 = proximo_rotulo();
    char rot1[20], rot2[20];
    sprintf(rot1, "R%d", r1);
    sprintf(rot2, "R%d", r2);

    if (tokenAtual.type == TOKEN_KEYWORD && strcmp(lexemaAtual, "se") == 0) {
        nextToken(); // consome 'se'
    } else {
        erroSintatico("Esperado 'se'.");
    }

    if (ehDelimitador(abreParenteses)) {
        nextToken(); // consome '('
    } else {
        erroSintatico("Esperado '(' apos 'se'.");
    }

    condicaoSe(); // (id|inteiro|real) (opRel|MOD) (id|inteiro|real)

    if (ehDelimitador(fechaParenteses)) {
        nextToken(); // consome ')'
    } else {
        erroSintatico("Esperado ')' apos expressao condicional.");
    }
    geradorCodigoIntermediario("DSVF", rot1);//desvia se falso

    if (tokenAtual.type == TOKEN_KEYWORD && strcmp(lexemaAtual, "entao") == 0) {
        nextToken(); // consome 'entao'
    } else {
        erroSintatico("Esperado 'entao'.");
    }

    codigo(); // Bloco de comandos no ramo 'entao'

    if (tokenAtual.type == TOKEN_KEYWORD && strcmp(lexemaAtual, "senao") == 0) {
        geradorCodigoIntermediario("DSVS", rot2); //desvia sempre
        geradorCodigoIntermediario(rot1, ": NADA");//marca o rotulo 
        nextToken(); // consome 'senao'
        codigo();    // Bloco de comandos no ramo 'senao'
        geradorCodigoIntermediario(rot2, ": NADA");//marca o rotulo
    }else {
        geradorCodigoIntermediario(rot1, ": NADA"); //marca o rotulo se não tem
    }

    if (tokenAtual.type == TOKEN_KEYWORD && strcmp(lexemaAtual, "fimse") == 0) {
        nextToken(); // consome 'fimse'
    } else {
        erroSintatico("Esperado 'fimse'.");
    }
}

// [X] repeticao_para -> para id de expressao ate expressao (passo expressao)? faca comando* fimpara
// TODO - CodigoMepa-Para (prioridade): o laco "para" nao gera nenhuma instrucao e nem confere se a variavel de controle foi declarada. Gerar: valor inicial + ARMZ da variavel; rotulo de inicio (NADA); CRVL variavel, CRCT limite, CMEG (ou CMAG se passo negativo); DSVF fim; corpo; CRVL, CRCT passo, SOMA, ARMZ; DSVS inicio; rotulo de fim (NADA). Usar proximo_rotulo() para os rotulos.
// TODO - Semantico-Para: variavel de controle deve estar declarada como inteiro; "passo" diferente de zero; registrar uso da variavel (registrarUsoDeVariavel).
void repeticaoPara() {
    if (tokenAtual.type == TOKEN_KEYWORD && strcmp(lexemaAtual, "para") == 0) {
        nextToken(); // consome 'para'
    } else {
        erroSintatico("Esperado 'para'.");
    }

    if (tokenAtual.type != TOKEN_ID) {
        erroSintatico("Esperado identificador no laco 'para'.");
    }

    TNo *controle = tokenAtual.attribute.table_index;
    verificarVariavelDeclarada(lexemaAtual);
    registrarUsoDeVariavel();

    casaToken(TOKEN_ID);

    if (tokenAtual.type == TOKEN_KEYWORD && strcmp(lexemaAtual, "de") == 0) {
        nextToken(); // consome 'de'
    } else {
        erroSintatico("Esperado 'de' no laco 'para'.");
    }

    int inicio = tokenAtual.type == TOKEN_NUM_INT ? tokenAtual.attribute.int_value : 0;

    casaToken(TOKEN_NUM_INT); // para id de inteiro ate inteiro

    if (tokenAtual.type == TOKEN_KEYWORD && strcmp(lexemaAtual, "ate") == 0) {
        nextToken(); // consome 'ate'
    } else {
        erroSintatico("Esperado 'ate' no laco 'para'.");
    }

    int limite = tokenAtual.type == TOKEN_NUM_INT ? tokenAtual.attribute.int_value : 0;
    int passo = 1;

    casaToken(TOKEN_NUM_INT);

    if (tokenAtual.type == TOKEN_KEYWORD && strcmp(lexemaAtual, "passo") == 0) {
        nextToken(); // consome 'passo'
        if (tokenAtual.type == TOKEN_NUM_INT) {
            passo = tokenAtual.attribute.int_value;
        }
        casaToken(TOKEN_NUM_INT); // passo: 'passo' inteiro
    }

    if (tokenAtual.type == TOKEN_KEYWORD && strcmp(lexemaAtual, "faca") == 0) {
        nextToken(); // consome 'faca'
    } else {
        erroSintatico("Esperado 'faca' no laco 'para'.");
    }

    if (passo == 0) {
        erroSemantico("O passo do laco 'para' nao pode ser zero.");
    }
    if (controle->endereco < 0) {
        erroSemantico("Variavel de controle do 'para' sem endereco MEPA.");
    }

    char endereco[32], valor[32], rotInicio[20], rotFim[20];
    snprintf(endereco, sizeof(endereco), "0, %d", controle->endereco);
    snprintf(rotInicio, sizeof(rotInicio), "R%d", proximo_rotulo());
    snprintf(rotFim, sizeof(rotFim), "R%d", proximo_rotulo());

    // Inicializa a variavel de controle
    snprintf(valor, sizeof(valor), "%d", inicio);
    geradorCodigoIntermediario("CRCT", valor);
    geradorCodigoIntermediario("ARMZ", endereco);

    // Testa se a variavel ainda esta dentro do limite
    geradorCodigoIntermediario(rotInicio, ": NADA");
    geradorCodigoIntermediario("CRVL", endereco);
    snprintf(valor, sizeof(valor), "%d", limite);
    geradorCodigoIntermediario("CRCT", valor);
    geradorCodigoIntermediario("CMEG", NULL);
    geradorCodigoIntermediario("DSVF", rotFim);

    codigo(); // Corpo do laco

    // Incrementa a variavel e volta ao teste
    geradorCodigoIntermediario("CRVL", endereco);
    snprintf(valor, sizeof(valor), "%d", passo);
    geradorCodigoIntermediario("CRCT", valor);
    geradorCodigoIntermediario("SOMA", NULL);
    geradorCodigoIntermediario("ARMZ", endereco);
    geradorCodigoIntermediario("DSVS", rotInicio);
    geradorCodigoIntermediario(rotFim, ": NADA");

    if (tokenAtual.type == TOKEN_KEYWORD && strcmp(lexemaAtual, "fimpara") == 0) {
        nextToken(); // consome 'fimpara'
    } else {
        erroSintatico("Esperado 'fimpara'.");
    }
}

// [X] repeticao_enquanto -> enquanto '(' expressao ')' faca comando* fimenquanto
// TODO - CodigoMepa-Enquanto: o esqueleto de rotulos/DSVF/DSVS existe, mas falta emitir a condicao antes do DSVF (ver condicaoEnquanto) e usar "Rn: NADA" nos rotulos de inicio e fim.
void repeticaoEnquanto() {
    int r_inicio = proximo_rotulo();
    int r_fim = proximo_rotulo();
    char rotInicio[20], rotFim[20];
    sprintf(rotInicio, "R%d", r_inicio);
    sprintf(rotFim, "R%d", r_fim);
    geradorCodigoIntermediario(rotInicio, ": NADA");//marca o inicio do loop
    if (tokenAtual.type == TOKEN_KEYWORD && strcmp(lexemaAtual, "enquanto") == 0) {
        nextToken(); // consome 'enquanto'
    } else {
        erroSintatico("Esperado 'enquanto'.");
    }

    if (ehDelimitador(abreParenteses)) {
        nextToken(); // consome '('
    } else {
        erroSintatico("Esperado '(' apos 'enquanto'.");
    }

    condicaoEnquanto(); // id operadorRelacional inteiro

    if (ehDelimitador(fechaParenteses)) {
        nextToken(); // consome ')'
    } else {
        erroSintatico("Esperado ')' apos expressao do 'enquanto'.");
    }
    geradorCodigoIntermediario("DSVF", rotFim);//desvia se falso para sair do loop
    // a regra do enquanto nao tem 'faca'; aceita-se opcionalmente (VisuAlg)
    if (tokenAtual.type == TOKEN_KEYWORD && strcmp(lexemaAtual, "faca") == 0) {
        nextToken(); // consome 'faca'
    }

    codigo();
    geradorCodigoIntermediario("DSVS", rotInicio);//desvia sempre para o inicio do loop
    geradorCodigoIntermediario(rotFim, ": NADA");//marca o fim do loop
    if (tokenAtual.type == TOKEN_KEYWORD && strcmp(lexemaAtual, "fimenquanto") == 0) {
        nextToken(); // consome 'fimenquanto'
    } else {
        erroSintatico("Esperado 'fimenquanto'.");
    }
}

// [X] retorno -> retorne expressao
// TODO - CodigoMepa-Retorno: retorne nao gera codigo. Avaliar a expressao, armazenar o valor no endereco de retorno da funcao (ARMZ com deslocamento negativo) e emitir o desvio para o fim da rotina (RTPR).
// TODO [X]- Semantico-RetornoFuncao: a professora nao conseguiu testar. Conferir as expressoes aceitas por retorne e o tipo retornado em relacao ao tipo declarado da funcao.
void retorno() {
    consumirKeyword("retorne");

    if (funcaoAtualMepa == NULL) {
        erroSemantico("'retorne' deve estar dentro de uma funcao.");
        return;
    }

    const char *tipoExpressao = expressao();

    if (strcmp(tipoRetornoFuncaoAtual, tipoExpressao) != 0 &&
        !(strcmp(tipoRetornoFuncaoAtual, "real") == 0 &&
          strcmp(tipoExpressao, "inteiro") == 0)) {
        char mensagem[160];
        snprintf(mensagem, sizeof(mensagem),
                 "Funcao declarada para retornar '%s', mas recebeu expressao do tipo '%s'.",
                 tipoRetornoFuncaoAtual, tipoExpressao);
        erroSemantico(mensagem);
        return;
    }

    int quantidade = funcaoAtualMepa->qtdParametros;
    char argumento[32];

    // Grava o resultado no espaco reservado antes dos argumentos.
    snprintf(argumento, sizeof(argumento), "1, %d", -quantidade - 4);
    geradorCodigoIntermediario("ARMZ", argumento);

    // Remove os argumentos e volta para a instrucao apos CHPR.
    snprintf(argumento, sizeof(argumento), "1, %d", quantidade);
    geradorCodigoIntermediario("RTPR", argumento);
}

// [X] comando -> leitura | escrita | condicional | repeticaoPara | repeticaoEnquanto | retorno | atribuicao
// TODO - Semantico-FuncaoComoProcedimento: o enunciado proibe usar funcao como procedimento (chamada solta como comando); funcao so pode aparecer em expressao ou atribuicao. Se o id chamado aqui tem ehFuncao == true, emitir erro semantico.
void comando() {
    if (tokenAtual.type == TOKEN_KEYWORD) {
        if (strcmp(lexemaAtual, "leia") == 0) {
            leitura();
        } else if (strcmp(lexemaAtual, "escreva") == 0 ||
                   strcmp(lexemaAtual, "escreval") == 0) {
            escrita();
        } else if (strcmp(lexemaAtual, "se") == 0) {
            condicional();
        } else if (strcmp(lexemaAtual, "para") == 0) {
            repeticaoPara();
        } else if (strcmp(lexemaAtual, "enquanto") == 0) {
            repeticaoEnquanto();
        } else if (strcmp(lexemaAtual, "retorne") == 0) {
            retorno();
        } else {
            erroSintatico("Comando nao reconhecido.");
        }
    } else if (tokenAtual.type == TOKEN_ID) {
        // Guarda o símbolo antes de variavel() avançar para o próximo token
        TNo *rotina = tokenAtual.attribute.table_index;
        variavel();

        if (tokenAtual.type == TOKEN_OP_ATRIBUTION) {
            atribuicao(rotina);
        } else if (ehDelimitador(abreParenteses)) {
            chamadaResto(rotina);
        } else if (rotina->ehProcedimento) {
            // Procedimento chamado sem parênteses recebe zero argumentos
            verificarQuantidadeArgumentos(rotina, 0);
        }
    } else {
        erroSintatico("Inicio de comando invalido.");
    }
}

/*
 [X] Decisão para diferenciar atribuição de chamada quando ambos começam com ID:
     A função codigo() consome uma sequência de comandos até encontrar palavras
     que sinalizam o encerramento de um bloco (ex: fimse, fimalgoritmo, etc.) ou o EOF.
*/
void codigo() {
    while (tokenAtual.type != TOKEN_EOF) {
        if (tokenAtual.type == TOKEN_KEYWORD) {
            // Se encontrar palavra que encerra bloco de comandos atual, interrompe o loop
            if (strcmp(lexemaAtual, "fimalgoritmo") == 0 ||
                strcmp(lexemaAtual, "senao") == 0 ||
                strcmp(lexemaAtual, "fimse") == 0 ||
                strcmp(lexemaAtual, "fimpara") == 0 ||
                strcmp(lexemaAtual, "fimenquanto") == 0 ||
                strcmp(lexemaAtual, "fimprocedimento") == 0 ||
                strcmp(lexemaAtual, "fimfuncao") == 0) {
                break;
            }
        }
        comando();
    }
}

/*
4. IMPLEMENTACAO DA GRAMATICA - DECLARACOES
tipo: inteiro | real | logico
Procedimentos: procedimento id abreParenteses  (id doisPontos tipo | virgula)+ fechaParenteses codigo fimprocedimento
Funções: funcao id abreParenteses (id doisPontos tipo | virgula)+ fechaParenteses doisPontos tipo inicio codigo fimfuncao

*/
void consumir(TokenNome tipoEsperado) {
    if (tokenAtual.type == tipoEsperado) {
        // nextToken() em vez de proximoToken(), para o token tambem ser impresso no .lex
        nextToken();
    } else {
        erroSintatico("Token inesperado.");
    }
}
// limite do vetor: caractere (uma letra) | inteiro | real. Devolve qual dos tres foi lido.
TokenNome limiteVetor() {
    TokenNome tipoLimite = tokenAtual.type;
    if (tipoLimite == TOKEN_NUM_INT || tipoLimite == TOKEN_NUM_FLOAT) {
        nextToken();
    } else if (tipoLimite == TOKEN_ID && strlen(lexemaAtual) == 1) {
        nextToken(); // caractere: [a-zA-Z]
    } else {
        erroSintatico("Limite de vetor invalido (esperado caractere, inteiro ou real).");
    }
    return tipoLimite;
}

// tipo: tipoBase | vetor '[' limite '..' limite ']' de tipoBase   (limites do mesmo tipo)
void tipo() {
    if (tokenAtual.type == TOKEN_KEYWORD && strcmp(lexemaAtual, "vetor") == 0) {
        nextToken(); // consome 'vetor'
        if (ehDelimitador(abreColchetes)) nextToken(); else erroSintatico("Esperado '[' apos 'vetor'.");
        TokenNome t1 = limiteVetor();
        if (ehDelimitador(pontoPonto)) nextToken(); else erroSintatico("Esperado '..' nos limites do vetor.");
        TokenNome t2 = limiteVetor();
        if (t1 != t2) erroSintatico("Os dois limites do vetor devem ser do mesmo tipo.");
        if (ehDelimitador(fechaColchetes)) nextToken(); else erroSintatico("Esperado ']' apos limites do vetor.");
        consumirKeyword("de");
        tipoBase();
    } else {
        tipoBase();
    }
}

//tipoBase: inteiro | real | logico | caractere
void tipoBase() {
    if (tokenAtual.type == TOKEN_KEYWORD && 
       (strcmp(lexemaAtual, "inteiro") == 0 || 
        strcmp(lexemaAtual, "real") == 0 || 
        strcmp(lexemaAtual, "caractere") == 0 || 
        strcmp(lexemaAtual, "logico") == 0)) {
        
        aplicarTipoNasVariaveisDeclaradas(lexemaAtual); // Validação Semântica
        nextToken(); // consome o tipo da variável
    } else {
        erroSintatico("Esperado um tipo valido (inteiro, real, caractere ou logico).");
    }
}

// ESCOPO DOS PARAMETROS DE ROTINAS
// Correcao: parametros de procedimento/funcao nao eram registrados como declarados, entao usar
// o parametro no corpo (ex.: escreva(n)) gerava falso "Variavel 'n' nao declarada".
// Como a tabela de simbolos e global e plana, o parametro vale so dentro da rotina: o estado
// anterior do identificador e guardado ao declarar o parametro e restaurado no fim da rotina.
// Assim, dois subprogramas podem ter parametros com o mesmo nome, e um parametro pode ter o
// mesmo nome de uma variavel global, sem falso erro de "ja foi declarada".
// (correcao feita com auxilio de IA - Claude)
#define MAX_PARAMETROS_ROTINA 20

typedef struct {
    TNo *no;                 // no da tabela de simbolos do parametro
    bool declarada;          // estado anterior do identificador
    bool usada;
    int linhaDeclaracao;
    char tipoSemantico[15];
} EstadoParametro;

static EstadoParametro parametrosRotina[MAX_PARAMETROS_ROTINA];
static int qtdParametrosRotina = 0;

static bool gerarCargaParametro(TNo *simbolo) {
    if (funcaoAtualMepa == NULL) {
        return false;
    }

    for (int i = 0; i < qtdParametrosRotina; i++) {
        if (parametrosRotina[i].no == simbolo) {
            char argumento[32];
            int deslocamento = i - qtdParametrosRotina - 3;

            snprintf(argumento, sizeof(argumento), "1, %d", deslocamento);
            geradorCodigoIntermediario("CRVL", argumento);
            return true;
        }
    }

    return false;
}

// Chamada com o token atual sendo o id do parametro, antes de consumi-lo.
// O tipo e aplicado depois por tipo() -> tipoBase() -> aplicarTipoNasVariaveisDeclaradas.
static void declararParametro(void) {
    TNo *no = tokenAtual.attribute.table_index;

    for (int i = 0; i < qtdParametrosRotina; i++) {
        if (parametrosRotina[i].no == no) { // mesmo nome duas vezes na mesma rotina
            char msg[120];
            sprintf(msg, "Parametro '%s' ja foi declarado na rotina.", no->ID);
            erroSemantico(msg);
        }
    }
    if (qtdParametrosRotina >= MAX_PARAMETROS_ROTINA) {
        erroSemantico("Numero maximo de parametros por rotina excedido.");
    }

    EstadoParametro *est = &parametrosRotina[qtdParametrosRotina++];
    est->no = no;
    est->declarada = no->declarada;
    est->usada = no->usada;
    est->linhaDeclaracao = no->linhaDeclaracao;
    strcpy(est->tipoSemantico, no->tipoSemantico);

    no->declarada = false; // libera o fluxo normal de declaracao (nao acusa "ja declarada")
    registrarIdsParaDeclaracao(tokenAtual, lexemaAtual);
}

// Chamada ao fim da rotina: devolve cada identificador ao estado que tinha antes dos parametros.
static void encerrarEscopoRotina(void) {
    for (int i = 0; i < qtdParametrosRotina; i++) {
        TNo *no = parametrosRotina[i].no;
        no->declarada = parametrosRotina[i].declarada;
        no->usada = parametrosRotina[i].usada;
        no->linhaDeclaracao = parametrosRotina[i].linhaDeclaracao;
        strcpy(no->tipoSemantico, parametrosRotina[i].tipoSemantico);
    }
    qtdParametrosRotina = 0;
}

// Procedimentos: procedimento id abreParenteses  (id doisPontos tipo | virgula)+ fechaParenteses codigo fimprocedimento
// TODO - CodigoMepa-Procedimento (prioridade): procedimentos nao geram codigo. Pular o corpo no fluxo principal (DSVS), emitir rotulo com ENPR nivel, AMEM das variaveis locais, corpo, DMEM e RTPR n (n = numero de parametros). Controlar nivel lexico e enderecos de parametros.
void procedimento() {
    consumirKeyword("procedimento"); // confere a palavra exata
    TNo *rotina = NULL;

    // Marca o identificador como nome de procedimento (como funcao() faz com ehFuncao):
    // sem isso, chamar o procedimento dava falso "Variavel 'nome' nao declarada".
    if (tokenAtual.type == TOKEN_ID) {
        tokenAtual.attribute.table_index->ehProcedimento = true;
        rotina = tokenAtual.attribute.table_index;
    }

    consumir(TOKEN_ID);      // id do procedimento

    // sem parametros nao ha parenteses (teste ProcedimentosSemParametros)
    if (tokenAtual.type == TOKEN_DELIMITADORES && tokenAtual.attribute.delimitadores == abreParenteses) {
        consumir(TOKEN_DELIMITADORES);

        // Lista de parâmetros: (id doisPontos tipo | virgula)+
        do {
            if (tokenAtual.type == TOKEN_ID) {
                declararParametro(); // registra o parametro como declarado dentro da rotina
                rotina->qtdParametros++; // Conta o parâmetro declarado
                consumir(TOKEN_ID);

                // doisPontos
                if (tokenAtual.type == TOKEN_DELIMITADORES && tokenAtual.attribute.delimitadores == doisPontos) {
                    consumir(TOKEN_DELIMITADORES);
                    tipo();
                } else {
                    erroSintatico("Esperado ':' apos o identificador do parametro.");
                }
            } else if (tokenAtual.type == TOKEN_DELIMITADORES && tokenAtual.attribute.delimitadores == virgula) {
                consumir(TOKEN_DELIMITADORES);
            } else {
                erroSintatico("Parametro invalido na declaracao do procedimento.");
            }
        } while (tokenAtual.type == TOKEN_ID ||
                (tokenAtual.type == TOKEN_DELIMITADORES && tokenAtual.attribute.delimitadores == virgula));

        // fechaParenteses
        if (tokenAtual.type == TOKEN_DELIMITADORES && tokenAtual.attribute.delimitadores == fechaParenteses) {
            consumir(TOKEN_DELIMITADORES);
        } else {
            erroSintatico("Esperado ')' na declaracao do procedimento.");
        }
    }

    // o teste do relatorio usa 'inicio' no procedimento (a regra nao tem), entao e opcional
    if (tokenAtual.type == TOKEN_KEYWORD && strcmp(lexemaAtual, "inicio") == 0) {
        nextToken();
    }

    // Corpo do procedimento
    codigo();

    // fimprocedimento
    consumirKeyword("fimprocedimento"); // confere a palavra exata
    encerrarEscopoRotina(); // parametros deixam de valer fora da rotina
}

//Funções: funcao id abreParenteses (id doisPontos tipo | virgula)+ fechaParenteses doisPontos tipo inicio codigo fimfuncao
// TODO - CodigoMepa-Funcao (prioridade): funcoes nao geram codigo. Alem do descrito em procedimento(), reservar espaco para o valor de retorno (AMEM 1 antes da chamada) e garantir que toda execucao termine com retorne. Registrar a funcao na tabela de simbolos com tipo de retorno e numero de parametros (ehFuncao ja existe em TNo).
void funcao() {
    consumirKeyword("funcao"); // confere a palavra exata
    TNo *rotina = NULL;
    // Marca o identificador como nome de função na tabela de símbolos
    if (tokenAtual.type == TOKEN_ID) {
        tokenAtual.attribute.table_index->ehFuncao = true;
        rotina = tokenAtual.attribute.table_index;
    }

    consumir(TOKEN_ID);      // id da função

    // abreParenteses
    if (tokenAtual.type == TOKEN_DELIMITADORES && tokenAtual.attribute.delimitadores == abreParenteses) {
        consumir(TOKEN_DELIMITADORES);
    } else {
        erroSintatico("Esperado '(' na declaracao da funcao.");
    }

    // Lista de parâmetros
    do {
        if (tokenAtual.type == TOKEN_ID) {
            declararParametro(); // registra o parametro como declarado dentro da rotina
            rotina->qtdParametros++; // Conta o parâmetro declarado
            consumir(TOKEN_ID);
            
            if (tokenAtual.type == TOKEN_DELIMITADORES && tokenAtual.attribute.delimitadores == doisPontos) {
                consumir(TOKEN_DELIMITADORES);
                tipo();
            } else {
                erroSintatico("Esperado ':' apos o identificador do parametro.");
            }
        } else if (tokenAtual.type == TOKEN_DELIMITADORES && tokenAtual.attribute.delimitadores == virgula) {
            consumir(TOKEN_DELIMITADORES);
        } else {
            erroSintatico("Parametro invalido na declaracao da funcao.");
        }
    } while (tokenAtual.type == TOKEN_ID || 
            (tokenAtual.type == TOKEN_DELIMITADORES && tokenAtual.attribute.delimitadores == virgula));

    // fechaParenteses
    if (tokenAtual.type == TOKEN_DELIMITADORES && tokenAtual.attribute.delimitadores == fechaParenteses) {
        consumir(TOKEN_DELIMITADORES);
    } else {
        erroSintatico("Esperado ')' na declaracao da funcao.");
    }

    // doisPontos para o tipo de retorno
    if (tokenAtual.type == TOKEN_DELIMITADORES && tokenAtual.attribute.delimitadores == doisPontos) {
        consumir(TOKEN_DELIMITADORES);
        // Guarda o tipo da funcao para validar retornos e chamadas em expressoes
        size_t tamanhoTipo = strlen(lexemaAtual);
        if (tamanhoTipo >= sizeof(tipoRetornoFuncaoAtual) ||
            tamanhoTipo >= sizeof(rotina->tipoSemantico)) {
            erroSintatico("Nome do tipo de retorno muito longo.");
        }

        memcpy(tipoRetornoFuncaoAtual, lexemaAtual, tamanhoTipo + 1);
        memcpy(rotina->tipoSemantico, lexemaAtual, tamanhoTipo + 1);
        tipo(); // Tipo de retorno da função
    } else {
        erroSintatico("Esperado ':' indicando o tipo de retorno da funcao.");
    }

    // Bloco de inicio e codigo
    consumirKeyword("inicio"); // confere a palavra exata
    rotina->rotuloMepa = proximo_rotulo();
    int rotuloDepois = proximo_rotulo();
    char entrada[20], depois[20];

    snprintf(entrada, sizeof(entrada), "R%d", rotina->rotuloMepa);
    snprintf(depois, sizeof(depois), "R%d", rotuloDepois);

    geradorCodigoIntermediario("DSVS", depois);
    geradorCodigoIntermediario(entrada, ": ENPR 1");

    funcaoAtualMepa = rotina;
    codigo();
    funcaoAtualMepa = NULL;

    geradorCodigoIntermediario(depois, ": NADA");

    // fimfuncao
    consumirKeyword("fimfuncao"); // confere a palavra exata
    encerrarEscopoRotina(); // parametros deixam de valer fora da rotina
}
// procedimentos e funcoes: o relatorio nao diz onde ficam; os testes mostram antes do 'var'.
// Aceita antes e depois do bloco var.
void declaracoesRotinas() {
    while (tokenAtual.type == TOKEN_KEYWORD &&
           (strcmp(lexemaAtual, "procedimento") == 0 || strcmp(lexemaAtual, "funcao") == 0)) {
        if (strcmp(lexemaAtual, "procedimento") == 0) {
            procedimento();
        } else {
            funcao();
        }
    }
}
/*
3. IMPLEMENTACAO DA GRAMATICA - ESTRUTURA GERAL
algoritmoAux: 'algoritmo' aspas cadeia aspas var inicio fimalgoritmo

*/
//algoritmo: 'algoritmo' aspas cadeia aspas var inicio fimalgoritmo
// algoritmo: 'algoritmo' TOKEN_ID (que já é a string entre aspas) [var] inicio codigo fimalgoritmo
// TODO - CodigoMepa-AlocacaoMemoria (prioridade): faltam AMEM e DMEM. Apos ler o bloco var, emitir AMEM n (n = total de variaveis/posicoes declaradas) logo depois do INPP; antes do PARA (em main) emitir DMEM n. Se houver rotinas, emitir DSVS para o rotulo do programa principal antes delas (ver MEPA5).
// TODO - Semantico-DeclaracaoDuplicada: o enunciado exige identificador unico e associado ao mesmo tipo em todo o codigo; conferir se o mesmo id e declarado duas vezes no bloco var (com tipos iguais ou diferentes) e se o nome do algoritmo conflita com variavel.
void algoritmo() {
    // 1. Reconhece a palavra-chave 'algoritmo'
    consumirKeyword("algoritmo"); // confere a palavra exata

    // 2. Reconhece o nome do algoritmo
    // Como o Scanner lê "nome_do_algoritmo" entre aspas e já retorna TOKEN_ID,
    // apenas consumimos esse TOKEN_ID diretamente.
    if (tokenAtual.type == TOKEN_ID) {
        nextToken();
    } else {
        erroSintatico("Esperado nome do algoritmo (cadeia de texto entre aspas).");
    }

    declaracoesRotinas();

    // 3. Bloco var (OBRIGATORIO no relatorio: var: 'var' id_lista)
    consumirKeyword("var");
    if (tokenAtual.type != TOKEN_ID) {
        erroSintatico("Esperado identificador apos 'var'.");
    }

    // Lê as declarações de variáveis até encontrar 'inicio'
    while (tokenAtual.type == TOKEN_ID) {
        idLista();

        if (ehDelimitador(doisPontos)) {
            nextToken(); // consome ':'
            tipo();
        } else {
            erroSintatico("Esperado ':' apos a lista de identificadores.");
        }
    }

    // Reserva espaco para as variaveis do bloco var
    if (enderecoAtual > 0) {
        char argumento[32];
        snprintf(argumento, sizeof(argumento), "%d", enderecoAtual);
        geradorCodigoIntermediario("AMEM", argumento);
    }

    declaracoesRotinas();

    // 4. Bloco inicio
    if (tokenAtual.type == TOKEN_KEYWORD && strcmp(lexemaAtual, "inicio") == 0) {
        nextToken(); // consome 'inicio'
    } else {
        erroSintatico("Esperado 'inicio' no algoritmo.");
    }

    // 5. Corpo de comandos
    codigo();

    // 6. Bloco fimalgoritmo
    if (tokenAtual.type == TOKEN_KEYWORD && strcmp(lexemaAtual, "fimalgoritmo") == 0) {
        nextToken(); // consome 'fimalgoritmo'
    } else {
        erroSintatico("Esperado 'fimalgoritmo'.");
    }
}
// [X] idLista -> id (',' id)*
// TODO - Semantico-PalavraReservadaComoNome: o enunciado proibe palavra reservada como nome de variavel. Hoje a palavra reservada chega como TOKEN_KEYWORD e cai em erro sintatico generico; testar (ex.: var se: inteiro) e emitir erro SEMANTICO dizendo que a palavra reservada nao pode ser usada como nome de variavel.
void idLista() {
    // Reconhece o primeiro identificador
    if (tokenAtual.type == TOKEN_ID) {
        // Atribui o endereco na ordem das declaracoes do bloco var
        TNo *simbolo = tokenAtual.attribute.table_index;
        if (simbolo->endereco == -1) {
            simbolo->endereco = enderecoAtual++;
        }
        registrarIdsParaDeclaracao(tokenAtual, lexemaAtual); // Validação Semântica
        nextToken();
    } else {
        erroSintatico("Esperado identificador na lista de variaveis.");
    }

    // Enquanto houver vírgula, consome a vírgula e o próximo identificador
    while (tokenAtual.type == TOKEN_DELIMITADORES && tokenAtual.attribute.delimitadores == virgula) {
        nextToken(); // consome ','
        if (tokenAtual.type == TOKEN_ID) {
            // Atribui o endereco na ordem das declaracoes do bloco var
            TNo *simbolo = tokenAtual.attribute.table_index;
            if (simbolo->endereco == -1) {
                simbolo->endereco = enderecoAtual++;
            }
            registrarIdsParaDeclaracao(tokenAtual, lexemaAtual); // Validação Semântica
            nextToken(); // consome o próximo ID
        } else {
            erroSintatico("Esperado identificador apos ',' na lista de variaveis.");
        }
    }
}
/*
7. TRATAMENTO DE ERROS SINTATICOS
[X] Interceptar qualquer token que nao bata com o que a gramatica esperava naquele ponto da analise.
[X] Exibir a mensagem exata "ERRO SINTATICO", informando o token incorreto e a linha do codigo fonte correspondente.
[X] Abortar imediatamente a execucao do programa (exit) apos identificar o erro.
*/
// mostra o token encontrado (o item 7 pede o token incorreto)
// TODO [x] - ErroSintatico17 (prioridade): repetir o teste original e conferir token, linha e encerramento. O caso recebeu OK; esclarecer o criterio do zero no sintatico antes de alterar a regra.
void erroSintatico(const char *msg){
    const char *nomeTipo;
    switch (tokenAtual.type) {
        case TOKEN_EOF:            nomeTipo = "fim de arquivo";        break;
        case TOKEN_ID:             nomeTipo = "identificador";         break;
        case TOKEN_NUM_INT:        nomeTipo = "numero inteiro";        break;
        case TOKEN_NUM_FLOAT:      nomeTipo = "numero real";           break;
        case TOKEN_OP_REL:         nomeTipo = "operador relacional";   break;
        case TOKEN_OP_ARIT:        nomeTipo = "operador aritmetico";   break;
        case TOKEN_OP_LOG:         nomeTipo = "operador logico";       break;
        case TOKEN_OP_ATRIBUTION:  nomeTipo = "operador de atribuicao"; break;
        case TOKEN_KEYWORD:        nomeTipo = "palavra reservada";     break;
        case TOKEN_DELIMITADORES:  nomeTipo = "delimitador";           break;
        case TOKEN_BOOLEANO:       nomeTipo = "booleano";              break;
        default:                   nomeTipo = "desconhecido";          break;
    }

    if (tokenAtual.type == TOKEN_KEYWORD) {
        fprintf(stderr, "ERRO SINTATICO na linha %d: %s (token encontrado: %s '%s')\n",
                tokenAtual.line, msg, nomeTipo, lexemaAtual);
    } else {
        fprintf(stderr, "ERRO SINTATICO na linha %d: %s (token encontrado: %s)\n",
                tokenAtual.line, msg, nomeTipo);
    }

    fecharAnalisador();
    
    exit(1);
}

/*
8. INTEGRACAO FINAL E ENTREGA
[ ] Garantir que o analisador lexico e o sintatico rodem juntos, no mesmo programa (o enunciado exige a entrega dos dois funcionando em conjunto).
[ ] Testar contra os proprios exemplos do Anexo I fornecidos pela professora.
[ ] Utilizar os nomes de modulos sugeridos no documento (nextToken / obterToken).
*/

//FUNÇÃO INICIAL PARA CONSEGUIR TESTAR/RODAR DEPOIS
// TODO - CodigoMepa (prioridade): reproduzir o falso erro com a entrada original da professora. Identificar a primeira regra que rejeita um trecho valido e comparar com a gramatica.
// TODO - Semantico-VariavelAtribuidaNaoUsada: o enunciado exige que toda variavel declarada e com valor atribuido seja usada no corpo do programa; portanto reportar erro semantico para variavel apenas atribuida e nunca usada (ex.: a <- 1 sem usar a) esta CORRETO. Conferir que registrarUsoDeVariavel conta so usos reais (operando, condicoes, escreva) e nao a propria atribuicao, e que a mensagem diz qual variavel.
void analisadorSintatico(FILE *arq) {
    iniciarAnalisador(arq);

    nextToken(); // Carrega o primeiro token (lookahead)
    algoritmo();

    // nada pode vir depois de 'fimalgoritmo'
    if (tokenAtual.type != TOKEN_EOF) {
        erroSintatico("Token inesperado apos 'fimalgoritmo'.");
    }

    // while (tokenAtual.type != TOKEN_EOF) {
    //     printf("[Parser Lookahead] Linha %d | Type: %d\n", tokenAtual.line, tokenAtual.type);
    //     nextToken();
    // }

    for (TNo *simbolo = tabelaSimbolos; simbolo != NULL; simbolo = simbolo->prox) {
        if (simbolo->declarada && !simbolo->usada) {
            fprintf(stderr, "ERRO SEMÂNTICO na linha %d: Variável '%s' declarada e não utilizada.\n",
                    simbolo->linhaDeclaracao, simbolo->ID);
            fecharAnalisador();
            exit(1);
        }
    }

    fecharAnalisador();
    printf("compilou\n");

    // imprime a tabela de simbolos ao final
    imprimirTabelaSimbolos(arquivoSaida);
}
/*
ETAPA 5 - GERAÇÃO DE CÓDIGO INTERMEDIÁRIO
*/
//foi utilizado inteligência artificial para compreender o enunciado (apenas a parte de geração de código)
//uso de ia para ajudar na compreensão na lógica exigida no geradorCodigoIntermediario
// TODO - MEPA: apos o teste valido passar pelo sintatico, verificar as instrucoes geradas para constantes, variaveis e operacoes. Executar a saida no MEPA e conferir o resultado.
// TODO - CodigoMepa-Formato (prioridade): o gerador imprime "INSTRUCAO argumento" crua. O InterprMEPA-2.0 do zip rejeita a saida atual com "syntax error". Ajustar rotulos para "Rn: NADA" e conferir com os exemplos MEPA5/MEPA7.1/MEPA7.2. ATENCAO: o enunciado diz que as variaveis sao referenciadas pelos nomes, mas esse interpretador espera enderecos (ARMZ 0, 1); confirmar com a professora qual maquina virtual MEPA e usada na correcao e adotar o formato dela (o endereco vem de busca_tabela_simbolos).
void geradorCodigoIntermediario(const char *instrucao, const char *argumento){
    if(saida_mepa !=NULL){
        if(argumento != NULL){
            fprintf(saida_mepa, "%s %s\n",instrucao, argumento);
        } else{
            fprintf(saida_mepa, "%s\n",instrucao);
        }
    }
}

//erro semantico
void erroSemantico(const char *sequencia) {
    fprintf(stderr, "ERRO SEMÂNTICO na linha %d: \"%s\"\n", linhaAtual, sequencia);
    fecharAnalisador();
    exit(1);
}

void iniciar_mepa(){
    saida_mepa = fopen("saida_mepa.txt", "w");
    if(saida_mepa == NULL){ 
        printf("Erro ao criar o arquivo da saída MEPA");//abre arquivo de saída dessa entrega
        //foi criado um arquivo separado para esta entrega com as instruções MEPA 
        exit(1);
    }
}

void fechar_mepa(){
    if(saida_mepa != NULL){
        fclose(saida_mepa);//fecha o arquivo de saída dessa entrega
    }
}
//foi usado IA aqui para entender se a função foi feita de corretamente. Confusão se a função devia ser recursiva.
int proximo_rotulo(){
   contadorRotulo++;//variável global
   return contadorRotulo;
}
//uso de IA para entender a lógica da função
// TODO - CodigoMepa-BuscaEndereco (prioridade): busca_tabela_simbolos nunca e chamada. Conforme o enunciado ela recebe o atributo_ID do token corrente e retorna o endereco da minitabela; se o id nao constar, deve gerar erro semantico na tela e finalizar a compilacao. Hoje ela faz exit(0) em silencio (parece sucesso, sem mensagem): trocar por erroSemantico(...). Chama-la na geracao de codigo onde o endereco for necessario.
int busca_tabela_simbolos(char atributo_ID[]){//parâmetro o atributo atributo_ID do token corrente (um vetor de caracteres)
    //já que a tabela de simbolos  foi implementada de forma parecida com uma lista, a busca tem que ser parecido com percorrer/buscar o valor, no caso o atributo_ID em lista tbm
    TNo *noAtual = tabelaSimbolos;
    while (noAtual != NULL){
        if(strcmp(noAtual->ID, atributo_ID)==0){//compara para ver se o ID do no atual bate com o id que foi passado como parametro
            // retorna o endereço da variável armazenado na minitabela de símbolos
            return noAtual->endereco;
        }
        noAtual = noAtual->prox; //próximo n
    }
    exit(0);//retorno por causa do warning
}

// TODO - Entrega: (1) colocar o nome dos integrantes do grupo no cabecalho deste arquivo fonte (hoje estao so no README.md); (2) entregar Readme.txt explicando ate onde o trabalho foi feito; (3) manter a declaracao do uso de IA no README ou em comentarios; (4) conferir sempre com gcc -g -Og -Wall compilador.c -o compilador, sem warnings, e retorno 0 ao final da execucao com sucesso.
// TODO - Semantico-EstruturaTNo: o enunciado define TNo com ID[16], endereco, tipo[7] e prox; o TNo atual usa ID[21] e tem campos extras (tipoSemantico, usada, linhaDeclaracao, declarada, ehFuncao, ehProcedimento). Confirmar com a professora se os campos extras sao aceitos ou se devem sair da struct (guardando essas informacoes em outra estrutura).
// TODO - Testes: criar casos de teste (atribuicao, aritmetica com precedencia, leia, se/senao, enquanto, para, vetor, procedimento, funcao e programas com erro semantico/sintatico) e executar cada saida_mepa.txt no InterprMEPA (./executaMepa -r -i saida_mepa.txt) comparando com o resultado esperado. Registrar os resultados no relatorio.
// TODO - Main: a saida MEPA e sempre "saida_mepa.txt" no diretorio atual (sobrescreve a cada execucao, inclusive em caso de erro, deixando arquivo parcial). Remover o arquivo parcial quando houver erro. O enunciado so pede um arquivo TXT com as instrucoes; manter o nome fixo, a menos que a professora defina outro.
int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "Uso: %s <arquivo-fonte>\n", argv[0]);
        return 1;
    }

    FILE *arq = fopen(argv[1], "r");
    if (arq == NULL) {
        fprintf(stderr, "Não foi possivel abrir o arquivo de entrada: %s\n", argv[1]);
        return 1;
    }

    char nomeSaida[256];
    sprintf(nomeSaida, "%s.lex", argv[1]);
    arquivoSaida = fopen(nomeSaida, "w");
    if (arquivoSaida == NULL) {
        // Apenas avisa no terminal sem dar crash/Access Denied
        fprintf(stderr, "[AVISO] Nao foi possivel criar '%s' (Acesso Negado no disco). Rodando apenas no terminal.\n\n", nomeSaida);
    }
    iniciar_mepa();
    geradorCodigoIntermediario("INPP", NULL);
    analisadorSintatico(arq);
    geradorCodigoIntermediario("PARA", NULL);
    fechar_mepa();

    if (arquivoSaida != NULL) {
        fclose(arquivoSaida);
    }
    
    return 0;
}

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "sqlite3.h"

#define MAX_PRODUTOS 50
#define ARQUIVO_DB "estoque.db"

typedef enum { PERFIL_ADMIN = 1, PERFIL_OPERADOR = 2 } TipoPerfil;

typedef struct {
    int codigo;
    char nome[50];
    char fornecedor[21]; /* limite de 20 caracteres */
    int quantidade;
    float preco;
} Produto;

sqlite3 *db = NULL;
TipoPerfil perfilLogado;

void cadastrarProduto(void);
void listarProdutos(void);
void buscarProduto(void);
void atualizarProduto(void);
void removerProduto(void);
void relatorioMovimentacoes(void); /* RF10 */
void registrarHistorico(const char *tipo, int codigo, const char *nome, const char *fornecedor, int quantidade, float preco);

int menu(void);
int ehNumero(const char *str);
int fazerLogin(void);
int abrirBanco(void);
void fecharBanco(void);
int inicializarBanco(void);
int contarProdutos(void);
int produtoExistePorCodigo(int codigo);
int produtoExistePorNome(const char *nome, int codigoIgnorar);

int main(void) {
    if (!abrirBanco()) {
        printf("\nNao foi possivel abrir o banco de dados '%s'.\n", ARQUIVO_DB);
        return 1;
    }

    if (!inicializarBanco()) {
        printf("\nErro ao inicializar o banco de dados.\n");
        fecharBanco();
        return 1;
    }

    if (!fazerLogin()) {
        printf("\nFalha na autenticacao. Encerrando programa...\n");
        fecharBanco();
        return 0;
    }

    int opcao;
    do {
        opcao = menu();
        switch (opcao) {
            case 1: cadastrarProduto(); break;
            case 2: listarProdutos(); break;
            case 3: buscarProduto(); break;
            case 4: atualizarProduto(); break;
            case 5:
                if (perfilLogado == PERFIL_ADMIN) {
                    removerProduto();
                } else {
                    printf("\nErro: Apenas administradores podem remover produtos!\n");
                }
                break;
            case 6: relatorioMovimentacoes(); break; /* RF10 */
            case 0:
                printf("\nDados ja estao salvos no banco SQLite. Saindo... Ate logo!\n");
                break;
            default:
                printf("\nOpcao invalida! Tente novamente.\n");
        }
    } while (opcao != 0);

    fecharBanco();
    return 0;
}

int abrirBanco(void) {
    int rc = sqlite3_open(ARQUIVO_DB, &db);
    if (rc != SQLITE_OK) {
        fprintf(stderr, "SQLite: %s\n", sqlite3_errmsg(db));
        return 0;
    }
    sqlite3_exec(db, "PRAGMA foreign_keys = ON;", NULL, NULL, NULL);
    sqlite3_exec(db, "PRAGMA journal_mode = WAL;", NULL, NULL, NULL);
    return 1;
}

void fecharBanco(void) {
    if (db != NULL) {
        sqlite3_close(db);
        db = NULL;
    }
}

int inicializarBanco(void) {
    const char *sql =
        "CREATE TABLE IF NOT EXISTS usuarios ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  usuario TEXT NOT NULL UNIQUE,"
        "  senha TEXT NOT NULL,"
        "  perfil INTEGER NOT NULL CHECK (perfil IN (1, 2))"
        ");"
        "CREATE TABLE IF NOT EXISTS produtos ("
        "  codigo INTEGER PRIMARY KEY CHECK (codigo BETWEEN 1 AND 50),"
        "  nome TEXT NOT NULL COLLATE NOCASE,"
        "  fornecedor TEXT NOT NULL DEFAULT '' CHECK (length(fornecedor) <= 20),"
        "  quantidade INTEGER NOT NULL CHECK (quantidade BETWEEN 0 AND 65535),"
        "  preco REAL NOT NULL CHECK (preco >= 0 AND preco <= 999999.99)"
        ");"
        "CREATE TABLE IF NOT EXISTS historico_movimentacoes ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  tipo_operacao TEXT NOT NULL CHECK (tipo_operacao IN ('CADASTRO', 'EXCLUSAO')),"
        "  codigo INTEGER NOT NULL,"
        "  nome TEXT NOT NULL,"
        "  fornecedor TEXT NOT NULL DEFAULT '',"
        "  quantidade INTEGER NOT NULL,"
        "  preco REAL NOT NULL"
        ");"
        "CREATE UNIQUE INDEX IF NOT EXISTS idx_produtos_nome "
        "  ON produtos(nome COLLATE NOCASE);"
        "INSERT OR IGNORE INTO usuarios (usuario, senha, perfil) VALUES "
        "  ('admin', 'admin123', 1),"
        "  ('operador', 'op123', 2);";

    char *erro = NULL;
    int rc = sqlite3_exec(db, sql, NULL, NULL, &erro);
    if (rc != SQLITE_OK) {
        fprintf(stderr, "Erro ao criar tabelas: %s\n", erro ? erro : "desconhecido");
        sqlite3_free(erro);
        return 0;
    }
    int possuiFornecedor = 0;
    sqlite3_stmt *colunas = NULL;
    if (sqlite3_prepare_v2(db, "PRAGMA table_info(produtos);", -1, &colunas, NULL) == SQLITE_OK) {
        while (sqlite3_step(colunas) == SQLITE_ROW) {
            const unsigned char *col = sqlite3_column_text(colunas, 1);
            if (col && strcmp((const char *)col, "fornecedor") == 0) possuiFornecedor = 1;
        }
        sqlite3_finalize(colunas);
    }
    if (!possuiFornecedor) {
        rc = sqlite3_exec(db, "ALTER TABLE produtos ADD COLUMN fornecedor TEXT NOT NULL DEFAULT '';", NULL, NULL, &erro);
        if (rc != SQLITE_OK) {
            fprintf(stderr, "Erro ao migrar tabela produtos: %s\n", erro ? erro : sqlite3_errmsg(db));
            sqlite3_free(erro);
            return 0;
        }
    }
    int possuiFornecedorHistorico = 0;
    colunas = NULL;
    if (sqlite3_prepare_v2(db, "PRAGMA table_info(historico_movimentacoes);", -1, &colunas, NULL) == SQLITE_OK) {
        while (sqlite3_step(colunas) == SQLITE_ROW) {
            const unsigned char *col = sqlite3_column_text(colunas, 1);
            if (col && strcmp((const char *)col, "fornecedor") == 0) possuiFornecedorHistorico = 1;
        }
        sqlite3_finalize(colunas);
    }
    if (!possuiFornecedorHistorico) {
        rc = sqlite3_exec(db, "ALTER TABLE historico_movimentacoes ADD COLUMN fornecedor TEXT NOT NULL DEFAULT '';", NULL, NULL, &erro);
        if (rc != SQLITE_OK) {
            fprintf(stderr, "Erro ao migrar historico: %s\n", erro ? erro : sqlite3_errmsg(db));
            sqlite3_free(erro);
            return 0;
        }
    }
    return 1;
}

void registrarHistorico(const char *tipo, int codigo, const char *nome, const char *fornecedor, int quantidade, float preco) {
    sqlite3_stmt *stmt = NULL;
    const char *sql =
        "INSERT INTO historico_movimentacoes (tipo_operacao, codigo, nome, fornecedor, quantidade, preco) "
        "VALUES (?, ?, ?, ?, ?, ?);";

    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        fprintf(stderr, "Aviso: Falha ao registrar historico: %s\n", sqlite3_errmsg(db));
        return;
    }

    sqlite3_bind_text(stmt, 1, tipo, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 2, codigo);
    sqlite3_bind_text(stmt, 3, nome, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 4, fornecedor, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 5, quantidade);
    sqlite3_bind_double(stmt, 6, preco);

    if (sqlite3_step(stmt) != SQLITE_DONE) {
        fprintf(stderr, "Aviso: Erro ao salvar no historico: %s\n", sqlite3_errmsg(db));
    }
    sqlite3_finalize(stmt);
}

int contarProdutos(void) {
    sqlite3_stmt *stmt = NULL;
    int total = 0;

    if (sqlite3_prepare_v2(db, "SELECT COUNT(*) FROM produtos;", -1, &stmt, NULL) != SQLITE_OK) {
        return 0;
    }
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        total = sqlite3_column_int(stmt, 0);
    }
    sqlite3_finalize(stmt);
    return total;
}

int produtoExistePorCodigo(int codigo) {
    sqlite3_stmt *stmt = NULL;
    int existe = 0;

    if (sqlite3_prepare_v2(db, "SELECT 1 FROM produtos WHERE codigo = ? LIMIT 1;", -1, &stmt, NULL) != SQLITE_OK) {
        return 0;
    }
    sqlite3_bind_int(stmt, 1, codigo);
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        existe = 1;
    }
    sqlite3_finalize(stmt);
    return existe;
}

int produtoExistePorNome(const char *nome, int codigoIgnorar) {
    sqlite3_stmt *stmt = NULL;
    int existe = 0;
    const char *sql =
        "SELECT 1 FROM produtos "
        "WHERE lower(nome) = lower(?) AND codigo != ? LIMIT 1;";

    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        return 0;
    }
    sqlite3_bind_text(stmt, 1, nome, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 2, codigoIgnorar);
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        existe = 1;
    }
    sqlite3_finalize(stmt);
    return existe;
}

int ehNumero(const char *str) {
    if (str == NULL || *str == '\0') return 0;
    for (int i = 0; str[i] != '\0'; i++) {
        if (!isdigit((unsigned char)str[i])) return 0;
    }
    return 1;
}

int fazerLogin(void) {
    char user[50], pass[50];
    int tentativas = 3;
    sqlite3_stmt *stmt = NULL;
    const char *sql =
        "SELECT perfil FROM usuarios WHERE usuario = ? AND senha = ? LIMIT 1;";

    printf("\n        AUTENTICACAO DO SISTEMA       \n");
    printf("=====================================\n");

    while (tentativas > 0) {
        printf("Usuario: ");
        fgets(user, sizeof(user), stdin);
        user[strcspn(user, "\n")] = '\0';

        printf("Senha: ");
        fgets(pass, sizeof(pass), stdin);
        pass[strcspn(pass, "\n")] = '\0';

        if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) == SQLITE_OK) {
            sqlite3_bind_text(stmt, 1, user, -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(stmt, 2, pass, -1, SQLITE_TRANSIENT);

            if (sqlite3_step(stmt) == SQLITE_ROW) {
                perfilLogado = (TipoPerfil)sqlite3_column_int(stmt, 0);
                sqlite3_finalize(stmt);
                printf("\nLogin efetuado com sucesso! Perfil: %s\n",
                       perfilLogado == PERFIL_ADMIN ? "ADMINISTRADOR" : "OPERADOR");
                return 1;
            }
            sqlite3_finalize(stmt);
        }

        tentativas--;
        if (tentativas > 0) {
            printf("\nUsuario ou senha incorretos. Tentativas restantes: %d\n\n", tentativas);
        }
    }

    return 0;
}

int menu(void) {
    int opcao;
    printf("\n=== ESTOQUE SQLite V4 [%s] ===\n",
           perfilLogado == PERFIL_ADMIN ? "ADMIN" : "OPERADOR");
    printf("=====================================\n");
    printf("1 - Cadastrar produto\n");
    printf("2 - Listar produtos\n");
    printf("3 - Buscar produto\n");
    printf("4 - Atualizar produto\n");
    if (perfilLogado == PERFIL_ADMIN) {
        printf("5 - Remover produto (Restrito Admin)\n");
    }
    printf("6 - Relatorio de movimentacoes \n");
    printf("0 - Sair\n");
    printf("-------------------------------------\n");
    printf("Escolha uma opcao: ");
    if (scanf("%d", &opcao) != 1) {
        while (getchar() != '\n');
        return -1;
    }
    getchar();
    return opcao;
}

void cadastrarProduto(void) {
    if (contarProdutos() >= MAX_PRODUTOS) {
        printf("\nErro: Limite maximo de %d produtos atingido!\n", MAX_PRODUTOS);
        return;
    }

    char entrada[50];
    Produto p;
    sqlite3_stmt *stmt = NULL;
    const char *sql =
        "INSERT INTO produtos (codigo, nome, fornecedor, quantidade, preco) VALUES (?, ?, ?, ?, ?);";

    printf("\n--- Cadastrar Produto ---\n");
    printf("Codigo ('V' para voltar): ");
    fgets(entrada, sizeof(entrada), stdin);
    entrada[strcspn(entrada, "\n")] = '\0';

    if (strcmp(entrada, "V") == 0 || strcmp(entrada, "v") == 0) {
        printf("Cadastro cancelado. Voltando ao menu...\n");
        return;
    }

    if (!ehNumero(entrada)) {
        printf("\nErro: O codigo deve conter apenas numeros!\n");
        return;
    }

    p.codigo = atoi(entrada);

    if (p.codigo < 1 || p.codigo > 50) {
        printf("\nErro: O valor do codigo deve ser um numero de 1 a 50!\n");
        return;
    }

    if (produtoExistePorCodigo(p.codigo)) {
        printf("\nErro: Ja existe um produto cadastrado com o codigo %d!\n", p.codigo);
        return;
    }

    printf("Nome: ");
    fgets(p.nome, sizeof(p.nome), stdin);
    p.nome[strcspn(p.nome, "\n")] = '\0';

    if (strlen(p.nome) == 0) {
        printf("\nErro: A descricao nao pode ser vazia!\n");
        return;
    }

    if (produtoExistePorNome(p.nome, -1)) {
        printf("\nErro: Ja existe um produto cadastrado com o nome '%s'!\n", p.nome);
        return;
    }

    char fornecedorEntrada[128];
    printf("Fornecedor (max. 20 caracteres): ");
    fgets(fornecedorEntrada, sizeof(fornecedorEntrada), stdin);
    fornecedorEntrada[strcspn(fornecedorEntrada, "\n")] = '\0';
    if (strlen(fornecedorEntrada) > 20) {
        printf("\nErro: O fornecedor deve ter no maximo 20 caracteres!\n");
        return;
    }
    strcpy(p.fornecedor, fornecedorEntrada);

    printf("Quantidade: ");
    if (scanf("%d", &p.quantidade) != 1) {
        while (getchar() != '\n');
        printf("\nErro: Entrada invalida para quantidade!\n");
        return;
    }
    if (p.quantidade < 0 || p.quantidade > 65535) {
        printf("\nErro: Quantidade deve ser um numero entre 0 e 65535!\n");
        while (getchar() != '\n');
        return;
    }

    printf("Preco: ");
    if (scanf("%f", &p.preco) != 1) {
        while (getchar() != '\n');
        printf("\nErro: Entrada invalida para preco!\n");
        return;
    }
    if (p.preco < 0.0f || p.preco > 999999.99f) {
        printf("\nErro: Preco deve ser entre R$0,00 e R$999999,99!\n");
        while (getchar() != '\n');
        return;
    }
    getchar();

    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        printf("\nErro ao preparar INSERT: %s\n", sqlite3_errmsg(db));
        return;
    }

    sqlite3_bind_int(stmt, 1, p.codigo);
    sqlite3_bind_text(stmt, 2, p.nome, -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, p.fornecedor, -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 4, p.quantidade);
    sqlite3_bind_double(stmt, 5, p.preco);

    if (sqlite3_step(stmt) != SQLITE_DONE) {
        printf("\nErro ao salvar produto: %s\n", sqlite3_errmsg(db));
        sqlite3_finalize(stmt);
        return;
    }

    sqlite3_finalize(stmt);

    registrarHistorico("CADASTRO", p.codigo, p.nome, p.fornecedor, p.quantidade, p.preco);

    printf("\nProduto cadastrado com sucesso no banco SQLite!\n");
}

void listarProdutos(void) {
    sqlite3_stmt *stmt = NULL;
    const char *sql =
        "SELECT codigo, nome, fornecedor, quantidade, preco FROM produtos ORDER BY codigo;";

    printf("\n--- Lista de Produtos ---\n");

    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        printf("Erro ao consultar produtos: %s\n", sqlite3_errmsg(db));
        return;
    }

    printf("%-8s | %-30s | %-20s | %-8s | %-10s\n", "Codigo", "Nome", "Fornecedor", "Qtd", "Preco");
    printf("-----------------------------------------------------------------------------------\n");

    int encontrados = 0;
    while (sqlite3_step(stmt) == SQLITE_ROW) {
        int codigo = sqlite3_column_int(stmt, 0);
        const unsigned char *nome = sqlite3_column_text(stmt, 1);
        const unsigned char *fornecedor = sqlite3_column_text(stmt, 2);
        int quantidade = sqlite3_column_int(stmt, 3);
        double preco = sqlite3_column_double(stmt, 4);

        printf("%-8d | %-30.30s | %-20.20s | %-8d | R$ %-7.2f\n",
               codigo, nome ? (const char *)nome : "", fornecedor ? (const char *)fornecedor : "", quantidade, preco);
        encontrados++;
    }

    sqlite3_finalize(stmt);

    if (encontrados == 0) {
        printf("Nenhum produto cadastrado.\n");
    }

    printf("\nPressione Enter para voltar ao menu...");
    getchar();
}

void buscarProduto(void) {
    if (contarProdutos() == 0) {
        printf("\nNenhum produto cadastrado no estoque.\n");
        return;
    }

    char entrada[50];
    int codigo;
    sqlite3_stmt *stmt = NULL;
    const char *sql =
        "SELECT codigo, nome, fornecedor, quantidade, preco FROM produtos WHERE codigo = ?;";

    printf("\n--- Buscar Produto ---\n");
    printf("Digite o codigo do produto (ou 'V' para voltar): ");
    fgets(entrada, sizeof(entrada), stdin);
    entrada[strcspn(entrada, "\n")] = '\0';

    if (strcmp(entrada, "V") == 0 || strcmp(entrada, "v") == 0) {
        return;
    }

    if (!ehNumero(entrada)) {
        printf("\nErro: Digite apenas numeros para o codigo!\n");
        return;
    }

    codigo = atoi(entrada);

    if (sqlite3_prepare_v2(db, sql, -1, &stmt, NULL) != SQLITE_OK) {
        printf("\nErro na busca: %s\n", sqlite3_errmsg(db));
        return;
    }

    sqlite3_bind_int(stmt, 1, codigo);

    if (sqlite3_step(stmt) == SQLITE_ROW) {
        const unsigned char *nome = sqlite3_column_text(stmt, 1);
        printf("\nProduto Encontrado:\n");
        printf("Codigo: %d\n", sqlite3_column_int(stmt, 0));
        const unsigned char *fornecedor = sqlite3_column_text(stmt, 2);
        printf("Nome: %s\n", nome ? (const char *)nome : "");
        printf("Fornecedor: %s\n", fornecedor ? (const char *)fornecedor : "");
        printf("Quantidade: %d\n", sqlite3_column_int(stmt, 3));
        printf("Preco: R$ %.2f\n", sqlite3_column_double(stmt, 4));
    } else {
        printf("\nProduto com codigo %d nao foi encontrado.\n", codigo);
    }

    sqlite3_finalize(stmt);
}

void atualizarProduto(void) {
    if (contarProdutos() == 0) {
        printf("\nNenhum produto cadastrado no estoque.\n");
        return;
    }

    char entrada[50];
    int codigo;
    sqlite3_stmt *stmt = NULL;
    Produto atual;
    const char *sqlBusca =
        "SELECT codigo, nome, fornecedor, quantidade, preco FROM produtos WHERE codigo = ?;";

    printf("\n--- Atualizar Produto ---\n");
    printf("Digite o codigo do produto a ser atualizado (ou 'V' para voltar): ");
    fgets(entrada, sizeof(entrada), stdin);
    entrada[strcspn(entrada, "\n")] = '\0';

    if (strcmp(entrada, "V") == 0 || strcmp(entrada, "v") == 0) {
        return;
    }

    if (!ehNumero(entrada)) {
        printf("\nErro: Codigo invalido!\n");
        return;
    }

    codigo = atoi(entrada);

    if (sqlite3_prepare_v2(db, sqlBusca, -1, &stmt, NULL) != SQLITE_OK) {
        printf("\nErro ao buscar produto: %s\n", sqlite3_errmsg(db));
        return;
    }

    sqlite3_bind_int(stmt, 1, codigo);
    if (sqlite3_step(stmt) != SQLITE_ROW) {
        printf("\nProduto com codigo %d nao foi encontrado.\n", codigo);
        sqlite3_finalize(stmt);
        return;
    }

    atual.codigo = sqlite3_column_int(stmt, 0);
    const unsigned char *nomeDb = sqlite3_column_text(stmt, 1);
    strncpy(atual.nome, nomeDb ? (const char *)nomeDb : "", sizeof(atual.nome) - 1);
    atual.nome[sizeof(atual.nome) - 1] = '\0';
    const unsigned char *fornecedorAtual = sqlite3_column_text(stmt, 2);
    strncpy(atual.fornecedor, fornecedorAtual ? (const char *)fornecedorAtual : "", sizeof(atual.fornecedor) - 1);
    atual.fornecedor[sizeof(atual.fornecedor) - 1] = '\0';
    atual.quantidade = sqlite3_column_int(stmt, 3);
    atual.preco = (float)sqlite3_column_double(stmt, 4);
    sqlite3_finalize(stmt);

    int opcaoSubmenu;
    do {
        printf("\n Editando Produto: %s (Codigo: %d)\n", atual.nome, atual.codigo);
        printf("=====================================\n");
        printf("1 - Alterar Codigo\n");
        printf("2 - Alterar Nome\n");
        printf("3 - Alterar Quantidade\n");
        printf("4 - Alterar Preco\n");
        printf("5 - Alterar Fornecedor\n");
        printf("0 - Voltar ao Menu Principal\n");
        printf("-------------------------------------\n");
        printf("Escolha o campo que deseja alterar: ");

        if (scanf("%d", &opcaoSubmenu) != 1) {
            while (getchar() != '\n');
            opcaoSubmenu = -1;
        }
        getchar();

        switch (opcaoSubmenu) {
            case 1: {
                char bufCodigo[50];
                printf("Novo Codigo (1 a 50): ");
                fgets(bufCodigo, sizeof(bufCodigo), stdin);
                bufCodigo[strcspn(bufCodigo, "\n")] = '\0';

                if (!ehNumero(bufCodigo)) {
                    printf("\nErro: Codigo invalido! Apenas numeros sao aceitos.\n");
                    break;
                }

                int novoCodigo = atoi(bufCodigo);
                if (novoCodigo < 1 || novoCodigo > 50) {
                    printf("\nErro: O codigo deve ser entre 1 e 50!\n");
                    break;
                }

                if (novoCodigo != atual.codigo && produtoExistePorCodigo(novoCodigo)) {
                    printf("\nErro: Ja existe um produto cadastrado com o codigo %d!\n", novoCodigo);
                    break;
                }

                if (sqlite3_prepare_v2(db,
                        "UPDATE produtos SET codigo = ? WHERE codigo = ?;",
                        -1, &stmt, NULL) != SQLITE_OK) {
                    printf("\nErro ao atualizar codigo: %s\n", sqlite3_errmsg(db));
                    break;
                }
                sqlite3_bind_int(stmt, 1, novoCodigo);
                sqlite3_bind_int(stmt, 2, atual.codigo);
                if (sqlite3_step(stmt) == SQLITE_DONE) {
                    atual.codigo = novoCodigo;
                    printf("\nCodigo alterado com sucesso!\n");
                } else {
                    printf("\nErro ao alterar codigo: %s\n", sqlite3_errmsg(db));
                }
                sqlite3_finalize(stmt);
                break;
            }

            case 2: {
                char novoNome[50];
                printf("Novo Nome/Descricao (max 50 carac.): ");
                fgets(novoNome, sizeof(novoNome), stdin);
                novoNome[strcspn(novoNome, "\n")] = '\0';

                if (strlen(novoNome) == 0) {
                    printf("\nNome invalido!\n");
                    break;
                }

                if (produtoExistePorNome(novoNome, atual.codigo)) {
                    printf("\nErro: Ja existe outro produto com o nome '%s'.\n", novoNome);
                    break;
                }

                if (sqlite3_prepare_v2(db,
                        "UPDATE produtos SET nome = ? WHERE codigo = ?;",
                        -1, &stmt, NULL) != SQLITE_OK) {
                    printf("\nErro ao atualizar nome: %s\n", sqlite3_errmsg(db));
                    break;
                }
                sqlite3_bind_text(stmt, 1, novoNome, -1, SQLITE_TRANSIENT);
                sqlite3_bind_int(stmt, 2, atual.codigo);
                if (sqlite3_step(stmt) == SQLITE_DONE) {
                    strncpy(atual.nome, novoNome, sizeof(atual.nome) - 1);
                    atual.nome[sizeof(atual.nome) - 1] = '\0';
                    printf("\nNome alterado com sucesso!\n");
                } else {
                    printf("\nErro ao alterar nome: %s\n", sqlite3_errmsg(db));
                }
                sqlite3_finalize(stmt);
                break;
            }

            case 3: {
                int novaQtd;
                printf("Nova Quantidade (0 a 65535): ");
                if (scanf("%d", &novaQtd) == 1 && novaQtd >= 0 && novaQtd <= 65535) {
                    getchar();
                    if (sqlite3_prepare_v2(db,
                            "UPDATE produtos SET quantidade = ? WHERE codigo = ?;",
                            -1, &stmt, NULL) != SQLITE_OK) {
                        printf("\nErro ao atualizar quantidade: %s\n", sqlite3_errmsg(db));
                        break;
                    }
                    sqlite3_bind_int(stmt, 1, novaQtd);
                    sqlite3_bind_int(stmt, 2, atual.codigo);
                    if (sqlite3_step(stmt) == SQLITE_DONE) {
                        atual.quantidade = novaQtd;
                        printf("\nQuantidade alterada com sucesso!\n");
                    } else {
                        printf("\nErro ao alterar quantidade: %s\n", sqlite3_errmsg(db));
                    }
                    sqlite3_finalize(stmt);
                } else {
                    while (getchar() != '\n');
                    printf("\nErro: Quantidade invalida (deve ser entre 0 e 65535)!\n");
                }
                break;
            }

            case 4: {
                float novoPreco;
                printf("Novo Preco (0 a 999999.99): ");
                if (scanf("%f", &novoPreco) == 1 && novoPreco >= 0.0f && novoPreco <= 999999.99f) {
                    getchar();
                    if (sqlite3_prepare_v2(db,
                            "UPDATE produtos SET preco = ? WHERE codigo = ?;",
                            -1, &stmt, NULL) != SQLITE_OK) {
                        printf("\nErro ao atualizar preco: %s\n", sqlite3_errmsg(db));
                        break;
                    }
                    sqlite3_bind_double(stmt, 1, novoPreco);
                    sqlite3_bind_int(stmt, 2, atual.codigo);
                    if (sqlite3_step(stmt) == SQLITE_DONE) {
                        atual.preco = novoPreco;
                        printf("\nPreco alterado com sucesso!\n");
                    } else {
                        printf("\nErro ao alterar preco: %s\n", sqlite3_errmsg(db));
                    }
                    sqlite3_finalize(stmt);
                } else {
                    while (getchar() != '\n');
                    printf("\nErro: Preco invalido (deve ser entre R$0,00 e R$999999,99)!\n");
                }
                break;
            }

            case 5: {
                char novoFornecedor[128];
                printf("Novo Fornecedor (max. 20 caracteres): ");
                fgets(novoFornecedor, sizeof(novoFornecedor), stdin);
                novoFornecedor[strcspn(novoFornecedor, "\n")] = '\0';
                if (strlen(novoFornecedor) > 20) {
                    printf("\nErro: O fornecedor deve ter no maximo 20 caracteres!\n");
                    break;
                }
                if (sqlite3_prepare_v2(db, "UPDATE produtos SET fornecedor = ? WHERE codigo = ?;", -1, &stmt, NULL) != SQLITE_OK) {
                    printf("\nErro ao atualizar fornecedor: %s\n", sqlite3_errmsg(db));
                    break;
                }
                sqlite3_bind_text(stmt, 1, novoFornecedor, -1, SQLITE_TRANSIENT);
                sqlite3_bind_int(stmt, 2, atual.codigo);
                if (sqlite3_step(stmt) == SQLITE_DONE) {
                    strncpy(atual.fornecedor, novoFornecedor, sizeof(atual.fornecedor) - 1);
                    atual.fornecedor[sizeof(atual.fornecedor) - 1] = '\0';
                    printf("\nFornecedor alterado com sucesso!\n");
                } else printf("\nErro ao alterar fornecedor: %s\n", sqlite3_errmsg(db));
                sqlite3_finalize(stmt);
                break;
            }
            case 0:
                printf("\nSaindo do menu de edicao...\n");
                break;

            default:
                printf("\nOpcao invalida! Tente novamente.\n");
        }
    } while (opcaoSubmenu != 0);
}

void removerProduto(void) {
    if (contarProdutos() == 0) {
        printf("\nNenhum produto cadastrado no estoque.\n");
        return;
    }

    sqlite3_stmt *stmt = NULL;
    const char *sqlLista =
        "SELECT codigo, nome, fornecedor, quantidade, preco FROM produtos ORDER BY codigo;";

    printf("                 PRODUTOS DISPONIVEIS PARA REMOCAO            \n");
    printf("===================================================================================\n");
    printf("%-8s | %-30s | %-20s | %-8s | %-10s\n", "Codigo", "Nome", "Fornecedor", "Qtd", "Preco");
    printf("-----------------------------------------------------------------------------------\n");

    if (sqlite3_prepare_v2(db, sqlLista, -1, &stmt, NULL) == SQLITE_OK) {
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            const unsigned char *nome = sqlite3_column_text(stmt, 1);
            const unsigned char *fornecedor = sqlite3_column_text(stmt, 2);
            printf("%-8d | %-30.30s | %-20.20s | %-8d | R$ %-7.2f\n",
                   sqlite3_column_int(stmt, 0), nome ? (const char *)nome : "",
                   fornecedor ? (const char *)fornecedor : "",
                   sqlite3_column_int(stmt, 3), sqlite3_column_double(stmt, 4));
        }
        sqlite3_finalize(stmt);
    }
    printf("===================================================================================\n");

    char entrada[50];
    int codigo;

    printf("\nDigite o codigo do produto a ser removido (ou 'V' para voltar): ");
    fgets(entrada, sizeof(entrada), stdin);
    entrada[strcspn(entrada, "\n")] = '\0';

    if (strcmp(entrada, "V") == 0 || strcmp(entrada, "v") == 0) {
        return;
    }

    if (!ehNumero(entrada)) {
        printf("\nErro: Digite apenas numeros para o codigo!\n");
        return;
    }

    codigo = atoi(entrada);

    if (sqlite3_prepare_v2(db,
            "SELECT codigo, nome, fornecedor, quantidade, preco FROM produtos WHERE codigo = ?;",
            -1, &stmt, NULL) != SQLITE_OK) {
        printf("\nErro ao buscar produto: %s\n", sqlite3_errmsg(db));
        return;
    }

    sqlite3_bind_int(stmt, 1, codigo);
    if (sqlite3_step(stmt) != SQLITE_ROW) {
        printf("\nProduto com codigo %d nao foi encontrado.\n", codigo);
        sqlite3_finalize(stmt);
        return;
    }

    Produto removido;
    removido.codigo = sqlite3_column_int(stmt, 0);
    const unsigned char *nomeRem = sqlite3_column_text(stmt, 1);
    strncpy(removido.nome, nomeRem ? (const char *)nomeRem : "", sizeof(removido.nome) - 1);
    removido.nome[sizeof(removido.nome) - 1] = '\0';
    const unsigned char *fornecedorRem = sqlite3_column_text(stmt, 2);
    strncpy(removido.fornecedor, fornecedorRem ? (const char *)fornecedorRem : "", sizeof(removido.fornecedor) - 1);
    removido.fornecedor[sizeof(removido.fornecedor) - 1] = '\0';
    removido.quantidade = sqlite3_column_int(stmt, 3);
    removido.preco = (float)sqlite3_column_double(stmt, 4);

    printf("\n--- Produto Selecionado ---\n");
    printf("Codigo: %d\n", removido.codigo);
    printf("Nome: %s\n", removido.nome);
    printf("Fornecedor: %s\n", removido.fornecedor);
    printf("Quantidade: %d\n", removido.quantidade);
    printf("Preco: R$ %.2f\n", removido.preco);
    printf("---------------------------\n");
    sqlite3_finalize(stmt);

    char confirmacao[10];
    printf("Tem certeza que deseja remover este produto? (S/N): ");
    fgets(confirmacao, sizeof(confirmacao), stdin);

    if (confirmacao[0] == 'S' || confirmacao[0] == 's') {
        if (sqlite3_prepare_v2(db, "DELETE FROM produtos WHERE codigo = ?;", -1, &stmt, NULL) != SQLITE_OK) {
            printf("\nErro ao remover: %s\n", sqlite3_errmsg(db));
            return;
        }
        sqlite3_bind_int(stmt, 1, codigo);
        if (sqlite3_step(stmt) == SQLITE_DONE) {
            registrarHistorico("EXCLUSAO", removido.codigo, removido.nome, removido.fornecedor, removido.quantidade, removido.preco);
            printf("\nProduto com codigo %d removido com sucesso!\n", codigo);
        } else {
            printf("\nErro ao remover produto: %s\n", sqlite3_errmsg(db));
        }
        sqlite3_finalize(stmt);
    } else {
        printf("\nRemocao cancelada pelo usuario.\n");
    }
}

void relatorioMovimentacoes(void) {
    sqlite3_stmt *stmt = NULL;
    const char *sqlCadastrados =
        "SELECT codigo, nome, fornecedor, quantidade, preco "
        "FROM historico_movimentacoes WHERE tipo_operacao = 'CADASTRO' ORDER BY id ASC;";
    const char *sqlExcluidos =
        "SELECT codigo, nome, fornecedor, quantidade, preco "
        "FROM historico_movimentacoes WHERE tipo_operacao = 'EXCLUSAO' ORDER BY id ASC;";

    printf("\n===================================================================================\n");
    printf("                     RELATORIO DE MOVIMENTACOES DO SISTEMA                   \n");
    printf("===================================================================================\n");

    printf("\n[1] RELATORIO DE ITENS CADASTRADOS NO SISTEMA\n");
    printf("-----------------------------------------------------------------------------------\n");
    printf("%-8s | %-30s | %-20s | %-8s | %-10s\n", "Codigo", "Descricao", "Fornecedor", "Qtd", "Preco");
    printf("-----------------------------------------------------------------------------------\n");

    int totalCad = 0;
    if (sqlite3_prepare_v2(db, sqlCadastrados, -1, &stmt, NULL) == SQLITE_OK) {
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            const unsigned char *nome = sqlite3_column_text(stmt, 1);
            const unsigned char *fornecedor = sqlite3_column_text(stmt, 2);
            printf("%-8d | %-30.30s | %-20.20s | %-8d | R$ %-7.2f\n",
                   sqlite3_column_int(stmt, 0), nome ? (const char *)nome : "",
                   fornecedor ? (const char *)fornecedor : "",
                   sqlite3_column_int(stmt, 3), sqlite3_column_double(stmt, 4));
            totalCad++;
        }
        sqlite3_finalize(stmt);
    }
    if (totalCad == 0) {
        printf("Nenhum registro de cadastro encontrado.\n");
    } else {
        printf("----------------------------------------------------------------------------------\n");
        printf("Total de registros de cadastro: %d\n", totalCad);
    }

    printf("\n[2] RELATORIO DE ITENS EXCLUIDOS DO SISTEMA\n");
    printf("-----------------------------------------------------------------------------------\n");
    printf("%-8s | %-30s | %-20s | %-8s | %-10s\n", "Codigo", "Descricao", "Fornecedor", "Qtd", "Preco");
    printf("-----------------------------------------------------------------------------------\n");

    int totalExc = 0;
    if (sqlite3_prepare_v2(db, sqlExcluidos, -1, &stmt, NULL) == SQLITE_OK) {
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            const unsigned char *nome = sqlite3_column_text(stmt, 1);
            const unsigned char *fornecedor = sqlite3_column_text(stmt, 2);
            printf("%-8d | %-30.30s | %-20.20s | %-8d | R$ %-7.2f\n",
                   sqlite3_column_int(stmt, 0), nome ? (const char *)nome : "",
                   fornecedor ? (const char *)fornecedor : "",
                   sqlite3_column_int(stmt, 3), sqlite3_column_double(stmt, 4));
            totalExc++;
        }
        sqlite3_finalize(stmt);
    }
    if (totalExc == 0) {
        printf("Nenhum registro de exclusao encontrado.\n");
    } else {
        printf("-----------------------------------------------------------------------------------\n");
        printf("Total de registros de exclusao: %d\n", totalExc);
    }

    printf("\n===================================================================================\n");
    printf("Pressione Enter para voltar ao menu...");
    getchar();
}
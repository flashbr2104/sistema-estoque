-- Schema do sistema de estoque (SQLite)
-- O programa cria essas tabelas automaticamente na primeira execução.
-- Este arquivo serve como documentação e para recriar o banco manualmente.

PRAGMA foreign_keys = ON;

CREATE TABLE IF NOT EXISTS usuarios (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    usuario TEXT NOT NULL UNIQUE,
    senha TEXT NOT NULL,
    perfil INTEGER NOT NULL CHECK (perfil IN (1, 2))
);

CREATE TABLE IF NOT EXISTS produtos (
    codigo INTEGER PRIMARY KEY CHECK (codigo BETWEEN 1 AND 50),
    nome TEXT NOT NULL COLLATE NOCASE,
    fornecedor TEXT NOT NULL DEFAULT '' CHECK (length(fornecedor) <= 20),
    quantidade INTEGER NOT NULL CHECK (quantidade BETWEEN 0 AND 65535),
    preco REAL NOT NULL CHECK (preco >= 0 AND preco <= 999999.99)
);

CREATE UNIQUE INDEX IF NOT EXISTS idx_produtos_nome ON produtos(nome COLLATE NOCASE);

-- Usuários padrão (iguais ao sistema original)
INSERT OR IGNORE INTO usuarios (usuario, senha, perfil) VALUES
    ('admin', 'admin123', 1),
    ('operador', 'op123', 2);

CREATE TABLE IF NOT EXISTS historico_movimentacoes (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    tipo_operacao TEXT NOT NULL CHECK (tipo_operacao IN ('CADASTRO', 'EXCLUSAO')),
    codigo INTEGER NOT NULL,
    nome TEXT NOT NULL,
    fornecedor TEXT NOT NULL DEFAULT '' CHECK (length(fornecedor) <= 20),
    quantidade INTEGER NOT NULL,
    preco REAL NOT NULL
);

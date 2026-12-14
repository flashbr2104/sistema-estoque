# Sistema de Estoque com SQLite

Protótipo em C de controle de estoque com banco **SQLite** real (`estoque.db`), no lugar do antigo arquivo `estoque.txt`.

## O que mudou em relação ao script original

| Antes | Agora |
|-------|-------|
| Array em memória + `estoque.txt` | Cada operação vai direto para o SQLite |
| Login com usuários fixos no código | Tabela `usuarios` no banco |
| Salvava só ao sair / após mudanças no arquivo texto | `INSERT` / `UPDATE` / `DELETE` / `SELECT` imediatos |

O menu, as validações e os perfis (admin / operador) continuam iguais. O campo **Fornecedor** foi acrescentado ao cadastro, consulta, listagem, edição, remoção e histórico, com limite de 20 caracteres.

## Estrutura do projeto

```
projeto-estoque/
├── estoque.c          # programa principal (integrado ao SQLite)
├── sqlite3.c / .h     # biblioteca SQLite (amalgamation oficial)
├── sqlite3.exe        # ferramenta de linha de comando (consulta manual)
├── schema.sql         # documentação do schema
├── estoque.db         # banco (criado na 1ª execução ou via schema.sql)
├── compilar.bat       # compila no Windows com gcc
└── README.md
```

## Como o banco está integrado

1. Na abertura, o programa chama `sqlite3_open("estoque.db")`.
2. `inicializarBanco()` cria as tabelas se ainda não existirem e insere os usuários padrão.
3. Cada ação do menu vira SQL:
   - cadastrar → `INSERT INTO produtos ...`
   - listar / buscar → `SELECT ...`
   - atualizar → `UPDATE produtos SET ...`
   - remover → `DELETE FROM produtos ...`
   - login → `SELECT perfil FROM usuarios ...`

Arquivo físico do banco: **`estoque.db`** (fica na mesma pasta do `.exe`).

### Tabelas

**usuarios**

| Campo   | Tipo    | Observação        |
|---------|---------|-------------------|
| id      | INTEGER | chave automática  |
| usuario | TEXT    | único             |
| senha   | TEXT    | texto simples*    |
| perfil  | INTEGER | 1=admin, 2=operador |

\*Adequado para protótipo acadêmico; em produção use hash de senha.

**produtos**

| Campo      | Tipo    | Regras                         |
|------------|---------|--------------------------------|
| codigo     | INTEGER | PK, entre 1 e 50               |
| nome       | TEXT    | único (case-insensitive)       |
| quantidade | INTEGER | 0 a 65535                      |
| fornecedor | TEXT    | até 20 caracteres               |
| preco      | REAL    | 0 a 999999.99                  |

## Como compilar e usar

### 1. Compilar

É necessário ter **gcc** (MinGW / LLVM-MinGW) no PATH.

```bat
compilar.bat
```

Ou manualmente:

```bat
gcc -O2 -std=c11 estoque.c sqlite3.c -o estoque.exe
```

### 2. Executar

```bat
estoque.exe
```

Na primeira execução o arquivo `estoque.db` é criado automaticamente.

### 3. Logins padrão

| Usuário   | Senha     | Perfil   |
|-----------|-----------|----------|
| admin     | admin123  | Admin    |
| operador  | op123     | Operador |

Admin pode remover produtos; operador não.

### 4. Consultar o banco “na mão”

```bat
sqlite3.exe estoque.db
```

Exemplos dentro do prompt do SQLite:

```sql
.tables
SELECT * FROM produtos;
SELECT * FROM usuarios;
.quit
```

## Como compartilhar com colegas

O SQLite guarda **tudo em um único arquivo** (`estoque.db`). Isso facilita o trabalho em grupo, com alguns cuidados:

### Opção A — Cada um com sua cópia (mais simples)

1. Compartilhem a pasta do projeto (ZIP, Google Drive, pendrive, Git).
2. Cada colega compila e roda localmente.
3. Cada um gera/usa o próprio `estoque.db`.

Bom para estudar e testar sem conflito.

### Opção B — Banco compartilhado (mesmo estoque)

1. Definam **um** arquivo `estoque.db` “oficial” (Drive, pasta de rede, repositório).
2. Todos apontam o programa para a **mesma pasta** onde está esse `.db` (o exe lê `estoque.db` do diretório atual).
3. Evitem editar ao mesmo tempo no mesmo arquivo pela rede: SQLite aguenta uso concorrente leve (modo WAL), mas pasta de rede pode corromper se vários gravarem juntos.

Fluxo recomendado em equipe:

1. Uma pessoa cadastra / atualiza.
2. Commita ou envia o `estoque.db` atualizado.
3. Os outros baixam a versão nova antes de continuar.

### Opção C — Git

- Versionem o código (`estoque.c`, `schema.sql`, `compilar.bat`).
- Podem versionar um `estoque.db` inicial **ou** só o `schema.sql` e cada um gera o banco.
- Evitem commit contínuo de um `.db` que muda o tempo todo (gera conflito binário). Alternativa: um colega é o “dono” do banco e os outros sincronizam por Drive.

### Recriar o banco do zero

```bat
del estoque.db
sqlite3.exe estoque.db < schema.sql
```

Ou simplesmente rode de novo o `estoque.exe` (ele recria as tabelas vazias + usuários padrão).

## Diagrama rápido do fluxo

```
[Usuário] → menu do estoque.exe
                ↓
         funções C (cadastrar, listar...)
                ↓
         API SQLite (sqlite3_prepare / step)
                ↓
            estoque.db  ← arquivo compartilhavel
```
🐳 Instalação do Docker

Para executar o Sistema de Estoque com SQLite utilizando Docker, é necessário instalar e configurar o Docker em sua máquina.

O Docker permite executar a aplicação em um ambiente isolado, facilitando a instalação, execução e distribuição do sistema, sem a necessidade de configurar manualmente todas as dependências.

Neste tutorial, apresentamos o processo de instalação para Windows e Linux (Ubuntu).

📌 1. Instalação no Windows

Para usuários do Windows, recomendamos o Docker Desktop, ferramenta oficial que disponibiliza o Docker Engine e permite gerenciar containers por meio de uma interface gráfica.

1.1. Acessar o site oficial

Primeiramente, acesse o site oficial do Docker:

🔗 Download do Docker Desktop

Selecione a opção de download para Windows.

!Site oficial do Docker

1.2. Baixar o instalador

Após acessar o site, clique em Download Docker Desktop e aguarde o download do instalador.

!Download do Docker

1.3. Instalar o Docker Desktop

Execute o arquivo baixado e siga as instruções apresentadas pelo instalador.

Mantenha habilitada a opção de utilizar o WSL 2 como backend, caso esteja disponível.
Aguarde a conclusão da instalação.
Reinicie o computador, caso seja solicitado.

!Instalação do Docker

1.4. Iniciar o Docker Desktop

Após a instalação:

Abra o Docker Desktop pelo menu Iniciar.
Aguarde a inicialização do Docker Engine.
Verifique se o Docker está em execução.

!Docker Desktop em execução

Importante: caso o WSL 2 ainda não esteja instalado, abra o PowerShell como administrador e execute:
powershell
wsl --install


Após a instalação, reinicie o computador, se necessário.

🐧 2. Instalação no Linux (Ubuntu)

Para usuários do Ubuntu, é possível instalar o Docker Engine diretamente pelo terminal, utilizando o repositório oficial do Docker.

2.1. Atualizar os pacotes do sistema

Abra o terminal e execute:

bash
sudo apt update
sudo apt upgrade -y

2.2. Instalar as dependências
bash
sudo apt install ca-certificates curl -y

2.3. Adicionar a chave oficial do Docker
bash
sudo install -m 0755 -d /etc/apt/keyrings

sudo curl -fsSL https://download.docker.com/linux/ubuntu/gpg \
-o /etc/apt/keyrings/docker.asc

sudo chmod a+r /etc/apt/keyrings/docker.asc

2.4. Adicionar o repositório oficial
bash
echo \
"deb [arch=$(dpkg --print-architecture) signed-by=/etc/apt/keyrings/docker.asc] https://download.docker.com/linux/ubuntu \
$(. /etc/os-release && echo "${UBUNTU_CODENAME:-$VERSION_CODENAME}") stable" | \
sudo tee /etc/apt/sources.list.d/docker.list > /dev/null

2.5. Instalar o Docker Engine
bash
sudo apt update

sudo apt install docker-ce docker-ce-cli containerd.io docker-buildx-plugin docker-compose-plugin -y

2.6. Testar a instalação

Execute o comando:

bash
sudo docker run hello-world


Se aparecer a mensagem de confirmação do Docker, a instalação foi concluída com sucesso.

✅ 3. Verificar a instalação

Para confirmar que o Docker está instalado corretamente, abra o terminal e execute:

bash
docker --version


Em seguida, execute:

bash
docker run hello-world


O primeiro comando apresenta a versão instalada do Docker. O segundo executa um container de teste para verificar se o ambiente está funcionando.

!Docker funcionando corretamente

🎉
## Executar com Docker (RFN07)

O projeto possui `Dockerfile` para compilar o código C e SQLite em uma imagem Linux. O banco `estoque.db` **não é embutido na imagem**: ele é criado no primeiro uso e mantido em um volume persistente.

### Pré-requisitos

- Docker Desktop no Windows/macOS ou Docker Engine no Linux.
- No Windows, Docker Desktop iniciado usando backend WSL 2.
- Acesso ao Docker Hub para publicar/baixar a imagem.

### Construir localmente

Na pasta que contém este `Dockerfile`:

```bash
docker build -t sist-estoque:local .
```

### Executar interativamente com dados persistentes

```bash
docker volume create estoque-dados
docker run --rm -it -v estoque-dados:/data sist-estoque:local
```

O `-it` conecta o menu interativo ao terminal. O volume `estoque-dados` preserva o banco entre execuções. Para encerrar, use a opção `0` no menu. O volume só é removido se você executar explicitamente `docker volume rm estoque-dados`.

### Publicar no Docker Hub

```bash
docker login
docker buildx create --name estoque-builder --use
docker buildx build --platform linux/amd64,linux/arm64 -t danielifce/sist-estoque:1.0 --push .
```

Para publicar também uma tag `latest`:

```bash
docker buildx build --platform linux/amd64,linux/arm64 -t danielifce/sist-estoque:1.0 -t danielifce/sist-estoque:latest --push .
```

### Executar a imagem publicada em outra máquina

```bash
docker pull danielifce/sist-estoque:latest
docker volume create estoque-dados
docker run --rm -it -v estoque-dados:/data danielifce/sist-estoque:latest
```

Cada computador terá seu próprio volume/banco, separado. O volume não é enviado ao Docker Hub.

### GitHub Codespaces

1. Envie o código e o `Dockerfile` para um repositório GitHub.
2. Abra o repositório em **Code > Codespaces > Create codespace**.
3. No terminal do Codespace, entre na pasta do projeto (onde está o Dockerfile).
4. Execute:

```bash
docker build -t sist-estoque:codespaces .
docker volume create estoque-dados
docker run --rm -it -v estoque-dados:/data sist-estoque:codespaces
```

O terminal do Codespace será o terminal interativo do sistema. O volume fica no ambiente do Codespace e não deve ser considerado backup; exporte o banco se precisar preservá-lo antes de excluir o Codespace.

### Observações

- Credenciais padrão do protótipo: `admin` / `admin123` e `operador` / `op123`.
- A imagem Linux é compilada no estágio de build; o `estoque.exe` do Windows não é usado.
- O banco de dados local `estoque.db` do ZIP é ignorado pelo Docker build. Um volume novo inicializa um banco independente.
- Para copiar o banco para fora do container/volume, use uma estratégia de backup/exportação SQLite; não compartilhe simultaneamente o mesmo arquivo SQLite por múltiplas máquinas via volume Docker.

### Captura de Tela do Código em Execução
<img width="1600" height="418" alt="image" src="https://github.com/user-attachments/assets/90d9573c-bdde-4bf7-8079-ed22edd6299c" />


<img width="1426" height="927" alt="image" src="https://github.com/user-attachments/assets/64b990e3-dec6-451e-b7a7-bdfe85b70c16" />

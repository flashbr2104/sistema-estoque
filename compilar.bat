@echo off
setlocal
cd /d "%~dp0"

where gcc >nul 2>&1
if errorlevel 1 (
    echo [ERRO] gcc nao encontrado no PATH.
    echo Instale MinGW-w64 / LLVM-MinGW e abra um novo terminal.
    echo Exemplo winget: winget install MartinStorsjo.LLVM-MinGW.UCRT
    exit /b 1
)

echo Compilando estoque.c + sqlite3.c ...
gcc -O2 -std=c11 estoque.c sqlite3.c -o estoque.exe
if errorlevel 1 (
    echo Compilacao falhou.
    exit /b 1
)

echo.
echo OK: estoque.exe gerado.
echo Execute: estoque.exe
echo O arquivo estoque.db sera criado automaticamente na primeira execucao.
endlocal

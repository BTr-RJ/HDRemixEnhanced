@echo off
cd /d "%~dp0"
echo O launcher vai abrir. Instale o jogo com o SEU pacote do jogo base (584108A4) e depois o
echo Title Update (TU_...). Quando o launcher mostrar a versao 0.0.2.3, feche-o sem clicar em
echo Jogar. Nao instale atualizacoes do programa.
echo.
start "" /wait ssf2t_hd_remix.exe
call 2-verificar.cmd

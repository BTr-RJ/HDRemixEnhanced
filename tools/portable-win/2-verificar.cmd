@echo off
cd /d "%~dp0"
echo == Ponte EOS (teste local, sem rede)
eos\eos-p2p-bridge.exe --self-test
if errorlevel 1 goto erro
echo == Jogo: arquivos base e TU, parametros da partida (abre o jogo por alguns segundos, sem EOS)
python\python.exe -I tools\eos-casual-direct.py validate --facts build-facts.json --exe ssf2t_hd_remix.exe --game-data game --out resultados\verificar-%RANDOM%
if errorlevel 1 goto erro
echo.
echo PRONTO para a partida.
pause
exit /b 0
:erro
echo.
echo FALHOU. Guarde o texto acima e a pasta resultados.
pause
exit /b 1

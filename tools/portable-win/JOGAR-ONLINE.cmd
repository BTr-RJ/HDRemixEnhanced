@echo off
rem Joga online pelo EOS: sem codigo, IP, porta, Dev Auth Tool ou SSH.
setlocal
cd /d "%~dp0"
rem Atraso de entrada em quadros (0 ou 1). Vale so para este PC.
if "%SSF2T_INPUT_DELAY%"=="" set SSF2T_INPUT_DELAY=1
python\python.exe -I tools\online.py --exe ssf2t_hd_remix.exe --game-data game --bridge eos\eos-p2p-bridge.exe --facts build-facts.json --home online %*
echo.
pause

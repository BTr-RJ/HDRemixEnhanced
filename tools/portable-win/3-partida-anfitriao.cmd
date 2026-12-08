@echo off
setlocal
cd /d "%~dp0"
if "%SSF2T_EOS_CONFIG%"=="" set /p SSF2T_EOS_CONFIG=Caminho do JSON EOS, FORA desta pasta (pode arrastar o arquivo): 
set "SSF2T_EOS_CONFIG=%SSF2T_EOS_CONFIG:"=%"
set DEVAUTH=
set /p DEVAUTH=Endereco do Dev Auth Tool [Enter = o que esta no JSON]: 
if not "%DEVAUTH%"=="" set SSF2T_EOS_DEV_AUTH_ADDRESS=%DEVAUTH%
python\python.exe -I tools\eos-casual-direct.py run --role host --listen 47000 --facts build-facts.json --exe ssf2t_hd_remix.exe --game-data game --bridge eos\eos-p2p-bridge.exe --out resultados\direct-%RANDOM%%RANDOM%
pause

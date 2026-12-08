@echo off
rem Mede neste PC o intervalo antigo (antes) e o novo (depois) da ponte. Leva uns 6 s e nao conecta a nada.
cd /d "%~dp0"
eos\eos-p2p-bridge.exe --timer-test > teste-tempo-ponte.txt 2>&1
type teste-tempo-ponte.txt
pause

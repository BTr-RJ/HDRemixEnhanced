@echo off
rem Teste: forca a partida a passar pelo Relay da Epic. Use o mesmo lancador nos dois PCs.
rem A janela deve mostrar "ponte: route=relay"; se mostrar route=direct, o teste nao vale.
call "%~dp0JOGAR-ONLINE.cmd" --route relay

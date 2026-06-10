@echo off
setlocal
cd /d %~dp0\..
if not exist build\novanode.exe call scripts\build.bat
cmake --build build --config Release
if not exist logs mkdir logs
if not exist data mkdir data
if not exist keys mkdir keys
build\novakeygen.exe --out keys --validators 4 --faults 1 --network 1 > nul
set COMMON=--validators 4 --faults 1 --lanes 6 --layout performance --verify-tiles 2 --lock-tiles 2 --execute-tiles 2 --pulse-ms 40 --receipt-target 127.0.0.1:9100 --wal-dir data --require-signatures --genesis-file keys\genesis.txt
start "np0" /B build\novanode.exe --id 0 --key-file keys\validator-0.key --bind 127.0.0.1:9000 --peer 127.0.0.1:9001 --peer 127.0.0.1:9002 --peer 127.0.0.1:9003 %COMMON% > logs\fault_node0.log 2>&1
start "np1" /B build\novanode.exe --id 1 --key-file keys\validator-1.key --bind 127.0.0.1:9001 --peer 127.0.0.1:9000 --peer 127.0.0.1:9002 --peer 127.0.0.1:9003 %COMMON% --drop-every 17 > logs\fault_node1.log 2>&1
start "np2" /B build\novanode.exe --id 2 --key-file keys\validator-2.key --bind 127.0.0.1:9002 --peer 127.0.0.1:9000 --peer 127.0.0.1:9001 --peer 127.0.0.1:9003 %COMMON% --delay-net-us 500 > logs\fault_node2.log 2>&1
start "np3" /B build\novanode.exe --id 3 --key-file keys\validator-3.key --bind 127.0.0.1:9003 --peer 127.0.0.1:9000 --peer 127.0.0.1:9001 --peer 127.0.0.1:9002 %COMMON% --equivocate-pulse > logs\fault_node3.log 2>&1
timeout /t 1 /nobreak > nul
build\novaflood.exe --target 127.0.0.1:9000 --target 127.0.0.1:9001 --target 127.0.0.1:9002 --target 127.0.0.1:9003 --listen 127.0.0.1:9100 --tx 10000 --batch 100 --pause-us 100 --lanes 6 --yellow-every 23 --red-every 97 --corrupt-every 89 --receipt-timeout-ms 5000
timeout /t 3 /nobreak > nul
taskkill /IM novanode.exe /F > nul 2>&1
endlocal

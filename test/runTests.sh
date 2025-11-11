#!/bin/bash

set -e

# setup
cat > expected1.txt << EOL
var_1    write    100 -> 200
var_1    read     200
var_1    write    200 -> 300
var_1    read     300
var_1    read     300
EOL

cat > expected2.txt << EOL
var_2    write    1000 -> 200
var_2    read     200
EOL

> gwatch_report.txt
> gwatch_status.txt

echo "----- [TEST] Running gwatch on test_target -----"

# run main command
./gwatch --var var_1 --exec ./test_target 1> gwatch_report1.txt 2> gwatch_status.txt
./gwatch --var var_2 --exec ./test_target 1> gwatch_report2.txt 2>> gwatch_status.txt


echo "----- [TEST] gwatch run finished. -----"

echo "[gwatch status output]:"
cat gwatch_status.txt
echo "-----------------------------------"
echo "[gwatch report output]:"
cat gwatch_report.txt
echo "-----------------------------------"

diff expected1.txt gwatch_report1.txt
rm expected1.txt


if [ $? -eq 0 ]; then
    echo ""
    echo "----- TEST 1 PASSED -----"
    echo "'gwatch' report output matches expected output."
    echo ""
    echo "Got:"
    cat gwatch_report1.txt
else
    echo ""
    echo "----- TEST 1 FAILED -----"
    echo "'gwatch' report output does not match expected output."
    echo ""
    echo "Expected:"
    cat expected1.txt
    echo ""
    echo "Got:"
    cat gwatch_report1.txt
fi

diff expected2.txt gwatch_report2.txt
rm expected2.txt

if [ $? -eq 0 ]; then
    echo ""
    echo "----- TEST 2 PASSED -----"
    echo "'gwatch' report output matches expected output."
    echo ""
    echo "Got:"
    cat gwatch_report2.txt
    exit 0
else
    echo ""
    echo "----- TEST 2 FAILED -----"
    echo "'gwatch' report output does not match expected output."
    echo ""
    echo "Expected:"
    cat expected2.txt
    echo ""
    echo "Got:"
    cat gwatch_report2.txt
    exit 1
fi
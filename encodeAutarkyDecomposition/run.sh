#!/bin/bash
if [ "$#" -ne 1 ]; then
    echo "Usage: ./run.sh input.cnf.xz"
    exit 1
fi
input=$1
NUMBERVARS=$(./autarkieSize $input)
output=./wcnf/$(basename $input .cnf.xz)
mkdir -p wcnf
tmpfile=$(mktemp)
unsat_found=false
for ((k = 2; k < $NUMBERVARS; k++)); do
    echo "Testing k=$k"
    ./encodeAutarkyDecomposition $input $output $k || exit 1
    ~/Bachelorprojekt/solvers/uwrmaxsat/build/release/bin/uwrmaxsat $output.wcnf > $tmpfile
    if grep -q "s UNSATISFIABLE" $tmpfile; then
        echo "UNSAT for k=$k"
        echo "Maximum number of buckets: $((k - 1))"
		unsat_found=true
        break
    elif grep -q "s OPTIMUM FOUND" $tmpfile; then
        continue
		#echo "SAT for k=$k"
    else
        echo "Unknown solver result for k=$k"
        break
    fi
done
if [ $unsat_found = false ]; then
	echo "Maximum number of buckets: $((k)) = Autarky size"
fi
rm -f $tmpfile
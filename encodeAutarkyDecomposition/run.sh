#!/bin/bash
if [ "$#" -ne 1 ]; then
    echo "Usage: ./run.sh input.cnf.xz"
    exit 1
fi
input=$1
NUMBERVARS=$(./autarkieSizeAndAlgoPartitions $input)
#echo $NUMBERVARS
output=./wcnf/$(basename $input .cnf.xz)
mkdir -p wcnf
tmpfile=$(mktemp)
false_found=false
for ((k = 1; k < $NUMBERVARS; k++)); do
    #echo "Testing k=$k"
    ./encodeAutarkyDecomposition $input $output $k || exit 1
    ~/Bachelorprojekt/solvers/uwrmaxsat/build/release/bin/uwrmaxsat $output.wcnf > $tmpfile
    result=$(./readWcnf $output.wcnf $tmpfile)
    if [ $result = false ]; then
        echo "false for k=$k"
        echo "Maximum number of buckets: $((k - 1)) k-1"
		false_found=true
        break
    elif [ $result = true ]; then
        #echo "true for k=$k"
        continue
    else
        echo "Unknown solver result for k=$k"
        break
    fi
done
if [ $false_found = false ]; then
	echo "Maximum number of buckets: $((k)) = Autarky size"
fi
rm -f $tmpfile $output.wcnf
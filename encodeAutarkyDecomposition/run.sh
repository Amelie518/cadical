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
solverUWR=~/Bachelorprojekt/solvers/uwrmaxsat/build/release/bin/uwrmaxsat
solver=~/Bachelorprojekt/solvers/Aperture/code/build/aperture_static
trap 'rm -f "$tmpfile" "$output.wcnf"' EXIT
read_solver_result() {
    local k=$1
    local result

    result=$(./readWcnf "$k" "$tmpfile")

    if [ "$result" = "no value found" ]; then
        echo "No objective value found (timeout). Setze b 0." >&2
        echo "b 0"
    else
        echo "$result"
    fi
}
# Fuehrt einen Solver-Aufruf aus und gibt das Ergebnis
# von readWcnf zurueck: "o zahl" oder "b zahl".
run_solver() {
    local k=$1
    local limit=$2

    echo "Testing k=$k (timeout: ${limit}s)" >&2

    if ! ./encodeAutarkyDecomposition "$input" "$output" "$k"; then
        echo "encoding_failed"
        return 0
    fi
    # Timeout des einzelnen Solver-Aufrufs.
    # Auch bei Timeout lesen wir das bisherige Ergebnis aus.
    timeout --signal=TERM --kill-after=5s "${limit}s" \
        "$solver" "$output.wcnf" > "$tmpfile" || true
    read_solver_result "$k"
}
run_solverUWR() {
    local k=$1
    local limit=$2

    echo "Testing k=$k (timeout: ${limit}s)" >&2

    if ! ./encodeAutarkyDecomposition "$input" "$output" "$k"; then
        echo "encoding_failed"
        return 0
    fi

    # Timeout des einzelnen Solver-Aufrufs.
    # Auch bei Timeout lesen wir das bisherige Ergebnis aus.
    timeout --signal=TERM --kill-after=5s "${limit}s" \
        "$solverUWR" "$output.wcnf" > "$tmpfile" || true
    read_solver_result "$k"
}
# saves best result
best_o=-1
best_b=-1
# --------------------------------------------------
# Phase 2: Binary Search
# --------------------------------------------------
echo "Autarky size: $NUMBERVARS"
echo
echo "Starting binary search (maximum 5000s)"
search_start=$(date +%s)
low=1
high=$NUMBERVARS
if [ "$best_o" -ge 0 ]; then
    low=$((best_o + 1))
else
    low=$((best_b + 1))
fi
# Die Autarky Size wurde bereits getestet.
high=$((NUMBERVARS - 1))
while [ "$low" -le "$high" ]; do
    elapsed=$(($(date +%s) - search_start))
    remaining=$((5000 - elapsed))
    # Gesamtzeit der binaeren Suche abgelaufen
    if [ "$remaining" -le 0 ]; then
        echo "Binary search time limit reached."
        break
    fi
    # Einzelnes Solver-Timeout auf maximal 500s begrenzen
    limit=1000
    if [ "$remaining" -lt "$limit" ]; then
        limit=$remaining
    fi
    k=$((low + (high - low) / 2))
    echo "Current interval: [$low, $high]"
    echo "Testing midpoint: $k"
    result=$(run_solver "$k" "$limit") || exit 1
    if [ "$result" = "encoding_failed" ]; then
        echo "Encoding failed for k=$k."
        echo "Setting upper bound to k-1."
        high=$((k - 1))
        continue
    fi
    read -r type value <<< "$result"
    if ! [[ "$value" =~ ^[0-9]+$ ]] || [[ "$type" != "o" && "$type" != "b" ]]; then
        echo "Unknown solver result: $result"
        exit 1
    fi
    if [ "$type" = "o" ]; then
        if [ "$value" -lt "$k" ]; then
            echo "o $value"
            exit 0
        fi
        if [ "$value" -eq "$k" ]; then
            best_o=$value
            low=$((k + 1))
        fi
    elif [ "$type" = "b" ]; then
        if [ "$value" -gt "$best_b" ]; then
            best_b=$value
        fi
        if [ "$best_o" -gt "$best_b" ]; then
            low=$((best_o + 1))
        else
            low=$((best_b + 1))
        fi
        high=$((k - 1))
    fi
done

# --------------------------------------------------
# Phase 3: Linear Search
# --------------------------------------------------

echo
echo "Starting linear search."
# Wenn wir bereits ein o gefunden haben, dort weitersuchen.
# Ansonsten beim letzten b + 1 beginnen.
if [ "$best_o" -ge 0 ]; then
    k=$((best_o + 1))
else
    k=$((best_b + 1))
fi
while [ "$k" -le "$NUMBERVARS" ]; do
    result=$(run_solverUWR "$k" 1000) || exit 1
    if [ "$result" = "ENCODING_FAILED" ]; then
        echo
        echo "Encoding failed for k=$k. Stopping linear search."
        if [ "$best_o" -ge 0 ]; then
            echo "Best result: o $best_o"
            echo "WARNING: Result is NOT necessarily optimal because encoding failed."
        else
            echo "No optimal result found."
            echo "Best known lower bound: b $best_b"
            echo "WARNING: No optimal result could be determined because encoding failed."
        fi
        exit 0
    fi
    read -r type value <<< "$result"
    if ! [[ "$value" =~ ^[0-9]+$ ]] || [[ "$type" != "o" && "$type" != "b" ]]; then
        echo "Unknown solver result: $result"
        exit 1
    fi
    if [ "$type" = "o" ]; then
        if [ "$value" -lt "$k" ]; then
            echo "o $value"
            exit 0
        fi
        if [ "$value" -eq "$k" ]; then
            best_o=$value
            k=$((k + 1))
        fi
    elif [ "$type" = "b" ]; then
        if [ "$value" -gt "$best_b" ]; then
            best_b=$value
        fi
        if [ "$best_o" -ge 0 ]; then
            echo
            echo "Best result: $best_o"
            echo "WARNING: Result is NOT necessarily optimal (timeout)."
        else
            echo
            echo "No o result found."
            echo "Best known lower bound: $best_b"
            echo "WARNING: No optimal result could be determined."
        fi
        exit 0
    fi
done

# Maximale Anzahl an Buckets erreicht
if [ "$best_o" -ge 0 ]; then
    echo
    echo "o $best_o autarky size"
else
    echo
    echo "No o result found."
    echo "Best known lower bound: $best_b"
    echo "Optimality could not be determined."
fi
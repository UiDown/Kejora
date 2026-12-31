#!/bin/sh
# Kejora melatih dirinya sendiri: main lawan diri -> latih jaringan baru -> tanding lawan yang lama -> ganti kalau lebih kuat.
# Kejora teaches itself: self-play -> train a new net -> match it against the current net -> keep it only if stronger.
# Usage: sh tools/improve.sh [minutes_of_selfplay] [threads]      (needs fastchess in PATH or $FASTCHESS)
set -e
cd "$(dirname "$0")/.."
MENIT=${1:-60}; INTI=${2:-$(nproc)}; FC=${FASTCHESS:-fastchess}
command -v "$FC" >/dev/null || { echo "fastchess not found (https://github.com/Disservin/fastchess)"; exit 1; }
make kejora train
mkdir -p latih
GEN=$(date +%s)
echo "1/3 self-play: $MENIT minutes x $INTI threads"
i=0
while [ "$i" -lt "$INTI" ]; do
    ./kejora data "latih/g${GEN}_$i.bin" 6000 "$GEN$i" "$MENIT" &
    i=$((i + 1))
done
wait
echo "2/3 training on every file in latih/"
./train latih/baru.net 30 0.9 latih/*.bin
echo "3/3 match: new net vs current net (SPRT)"
cp kejora latih/uji-engine
KEJORA_NET="$PWD/latih/baru.net" ; export KEJORA_NET
printf '#!/bin/sh\nKEJORA_NET="%s" exec "%s" "$@"\n' "$PWD/latih/baru.net" "$PWD/latih/uji-engine" > latih/baru.sh
printf '#!/bin/sh\nunset KEJORA_NET; exec "%s" "$@"\n' "$PWD/latih/uji-engine" > latih/lama.sh
chmod +x latih/baru.sh latih/lama.sh
unset KEJORA_NET
"$FC" -engine cmd="$PWD/latih/baru.sh" name=new -engine cmd="$PWD/latih/lama.sh" name=old \
    -each tc=8+0.08 option.Hash=16 -openings file=tools/openings.epd format=epd order=random \
    -rounds 2000 -games 2 -repeat -concurrency "$INTI" -sprt elo0=0 elo1=5 alpha=0.05 beta=0.05 | tee latih/match.log
if grep -q "H1 was accepted" latih/match.log; then
    cp net/kejora.net "latih/previous-$GEN.net"; cp latih/baru.net net/kejora.net
    echo "PROMOTED: the new net is stronger. Rebuild with: make -B kejora"
else
    echo "Not promoted (no proof of extra strength)."
fi

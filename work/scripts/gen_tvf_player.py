#!/usr/bin/env python3
"""Genera mod/src/tvf_player.h: ids (ShortGuid de la entidad dentro de su composite) de los TriggerVolumeFilter cuyo filtro
exige a la jugadora, sacados de los volcados de work/evidence/cathode/commands/*.tsv.gz (cathode-dump).

El filtro se evalúa recursivamente: FilterIsAPlayer = la exige; FilterAnd = la exige si alguna rama la exige; FilterOr =
solo si todas; FilterNot y el resto = no. Si el mismo id aparece con resultados distintos (otro composite), queda afuera.
Uso: python3 -I work/scripts/gen_tvf_player.py  (escribe mod/src/tvf_player.h e imprime un resumen)
"""
import collections
import glob
import gzip
import os

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
DUMPS = os.path.join(ROOT, "work", "evidence", "cathode", "commands")
OUT = os.path.join(ROOT, "mod", "src", "tvf_player.h")


def rows(path):
    with gzip.open(path, "rt", encoding="utf-8", errors="replace") as f:
        for line in f:
            if line.startswith("#") or line.startswith("pid\t"):
                continue
            r = line.rstrip("\n").split("\t")
            if len(r) >= 9:
                yield r


def main():
    verdict = collections.defaultdict(set)  # id -> {True, False}
    levels = 0
    for path in sorted(glob.glob(os.path.join(DUMPS, "*.tsv.gz"))):
        levels += 1
        ents = {}  # (composite, id) -> (tipo, [ids de filter>])
        tvfs = []
        for r in rows(path):
            comp = r[7].rsplit("/", 1)[0]
            filt = [lk.split(">")[1].split(".")[0] for lk in r[8].split(",") if lk.startswith("filter>")]
            ents[(comp, r[2])] = (r[5], filt)
            if r[5] == "TriggerVolumeFilter":
                tvfs.append((comp, r[2], filt))

        def needs_player(comp, eid, depth=0):
            e = ents.get((comp, eid))
            if not e or depth > 16:
                return False
            t, kids = e
            if t == "FilterIsAPlayer":
                return True
            if t == "FilterAnd":
                return any(needs_player(comp, k, depth + 1) for k in kids)
            if t == "FilterOr":
                return bool(kids) and all(needs_player(comp, k, depth + 1) for k in kids)
            return False

        for comp, eid, filt in tvfs:
            verdict[eid].add(bool(filt) and any(needs_player(comp, k) for k in filt))
    ids = sorted(int(k, 16) for k, v in verdict.items() if v == {True})
    mixed = sum(1 for v in verdict.values() if len(v) > 1)
    with open(OUT, "w", encoding="utf-8") as f:
        f.write("/* Generado por work/scripts/gen_tvf_player.py desde %d volcados de cathode-dump: ids de los TriggerVolumeFilter\n" % levels)
        f.write(" * cuyo filtro exige a la jugadora (%d; %d ids descartados por aparecer con filtros distintos). No editar a mano. */\n" % (len(ids), mixed))
        f.write("#ifndef AIMP_TVF_PLAYER_H\n#define AIMP_TVF_PLAYER_H\n#include <stdint.h>\n")
        f.write("static const uint32_t k_tvf_player[%d] = {\n" % len(ids))
        for i in range(0, len(ids), 8):
            f.write("    " + ", ".join("0x%08Xu" % x for x in ids[i:i + 8]) + ",\n")
        f.write("};\n#endif\n")
    print("%d niveles, %d TriggerVolumeFilter distintos, %d exigen a la jugadora, %d mezclados -> %s" %
          (levels, len(verdict), len(ids), mixed, os.path.relpath(OUT, ROOT)))


if __name__ == "__main__":
    main()

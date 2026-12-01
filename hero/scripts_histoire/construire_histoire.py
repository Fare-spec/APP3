#!/usr/bin/env python3
"""Rebuild the story from carte.txt as readable text.

Produces two files next to the map:
  histoire_gagnante.txt : the winning route (CHEMIN_GAGNE from src/main.rs),
                          pages in the order the story is actually read.
  histoire_complete.txt : every page, in first-visit reading order
                          (depth-first from 'debut', choices taken in order).

Usage: python3 -I construire_histoire.py [carte.txt] [src/main.rs]
"""
import re
import sys
from pathlib import Path

ROOT = "debut"


def charger(chemin):
    carte = {}
    for ligne in chemin.read_text(encoding="utf-8").splitlines():
        parts = ligne.split("\t", 2)
        if len(parts) < 3:
            continue
        pid, opts, texte = parts
        lignes_texte = texte.replace("\\n", "\n").split("\n")
        propre = "\n".join(l.strip() for l in lignes_texte).strip()
        carte[pid] = ([o for o in opts.split(",") if o], propre)
    return carte


def ordre_lecture(carte):
    """Preorder DFS from ROOT, each page listed at its first visit."""
    ordre = [ROOT]
    vus = {ROOT}
    pile = [iter(carte[ROOT][0])]
    while pile:
        suivant = next(pile[-1], None)
        if suivant is None:
            pile.pop()
            continue
        if suivant in vus or suivant not in carte:
            continue
        vus.add(suivant)
        ordre.append(suivant)
        pile.append(iter(carte[suivant][0]))
    return ordre


def chemin_gagnant(main_rs):
    texte = main_rs.read_text(encoding="utf-8")
    trouve = re.search(r"CHEMIN_GAGNE:\s*\[[^\]]*\]\s*=\s*\[(.*?)\];", texte, re.S)
    if trouve is None:
        raise SystemExit(f"CHEMIN_GAGNE introuvable dans {main_rs}")
    bloc = trouve.group(1)
    return [(int(i), int(n)) for i, n in re.findall(r"\((\d+),\s*(\d+)\)", bloc)]


def rejouer(carte, chemin):
    """Return the list of (page_id, choice_index_taken) along the route."""
    etapes = []
    p = ROOT
    for k, (i, n) in enumerate(chemin):
        opts = carte[p][0]
        if len(opts) != n or i >= len(opts):
            raise SystemExit(f"Route incoherente a l'etape {k} (page {p}, {len(opts)} choix, attendu {n})")
        etapes.append((p, i))
        p = opts[i]
    etapes.append((p, None))
    return etapes


def fiche(carte, pid, numero, positions):
    opts, texte = carte[pid]
    lignes = [f"=== p. {numero}  [{pid}] ===", texte]
    if not opts:
        lignes.append("*** GAGNÉ ***" if "gagné" in texte else "*** FIN ***")
    else:
        lignes.append("Choix :")
        for k, o in enumerate(opts, 1):
            if o in positions:
                lignes.append(f"  {k}) -> p. {positions[o]} [{o}]")
            else:
                lignes.append(f"  {k}) -> [{o}]")
    return "\n".join(lignes) + "\n"


def ecrire_complete(carte, sortie):
    ordre = ordre_lecture(carte)
    positions = {pid: n for n, pid in enumerate(ordre, 1)}
    with sortie.open("w", encoding="utf-8") as f:
        f.write(f"Histoire complète : {len(ordre)} pages, dans l'ordre de première lecture.\n\n")
        for pid in ordre:
            f.write(fiche(carte, pid, positions[pid], positions) + "\n")
    return len(ordre)


def ecrire_gagnante(carte, etapes, sortie):
    ordre = [p for p, _ in etapes]
    positions = {pid: n for n, pid in enumerate(ordre, 1)}
    with sortie.open("w", encoding="utf-8") as f:
        f.write(f"Histoire gagnante : {len(etapes)} pages, dans l'ordre de la route gagnante.\n\n")
        for pid, choix in etapes:
            opts, texte = carte[pid]
            f.write(f"=== p. {positions[pid]}  [{pid}] ===\n{texte}\n")
            if choix is None:
                f.write("*** GAGNÉ ***\n\n" if "gagné" in texte else "*** FIN ***\n\n")
            else:
                f.write(f"(choix pris : {choix + 1}/{len(opts)} -> p. {positions[opts[choix]] if opts[choix] in positions else '?'} [{opts[choix]}])\n\n")


def main():
    carte_src = Path(sys.argv[1]) if len(sys.argv) > 1 else Path("carte.txt")
    main_rs = Path(sys.argv[2]) if len(sys.argv) > 2 else Path("src/main.rs")
    carte = charger(carte_src)
    print(f"{len(carte)} pages chargees depuis {carte_src}")

    etapes = rejouer(carte, chemin_gagnant(main_rs))
    gagnante = carte_src.with_name("histoire_gagnante.txt")
    ecrire_gagnante(carte, etapes, gagnante)
    print(f"route gagnante : {len(etapes)} pages -> {gagnante}")

    complete = carte_src.with_name("histoire_complete.txt")
    n = ecrire_complete(carte, complete)
    print(f"histoire complete : {n} pages -> {complete}")


if __name__ == "__main__":
    main()

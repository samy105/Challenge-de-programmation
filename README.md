# PierreGasly

Pilote C pour le challenge Grand Prix F1.

Objectif : terminer les courses tout en osant doubler. Cette version garde la base prudente du pilote BFS, mais ajoute une logique de dépassement :

- si un adversaire est proche devant selon la distance vers l'arrivée, le score favorise une trajectoire latérale sûre ;
- si le boost permet de passer devant sans collision et sans manque de carburant, il est davantage accepté ;
- sur les cartes où le détour latéral coûte trop cher, le pilote redevient plus classique pour éviter de se saboter ;
- les collisions, le sable, le hors-piste et le carburant restent prioritaires.

Compilation :
```bash
make
```

Installation depuis la racine du gestionnaire de course :
```bash
make install
```

Nettoyage :
```bash
make clean
```

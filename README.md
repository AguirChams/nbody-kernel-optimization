# N-Body Simulation – Implémentation et Optimisation du Kernel


## 1. Implémentation des fonctions manquantes

### Fonctions implémentées
Toutes les fonctions demandées dans le fichier `kernels.c` ont été implémentées :

- opérations vectorielles : `add_vectors`, `sub_vectors`, `scale_vector`, `mod`
- initialisation du système : `init_system`
- calcul des accélérations gravitationnelles
- mise à jour des vitesses
- mise à jour des positions
- gestion des collisions
- fonction principale de simulation : `simulate`
- libération de la mémoire : `free_memory`

### Justification
- Les opérations vectorielles sont implémentées explicitement pour assurer la clarté et la correction des calculs.
- Le calcul des accélérations repose sur un modèle N-body classique, avec interaction gravitationnelle entre toutes les particules.
- Les positions et vitesses sont mises à jour à chaque itération de simulation.
- Les collisions sont modélisées par un échange des vitesses, hypothèse cohérente pour des particules de masses identiques.
- Le rebouclage spatial permet aux particules de rester dans la fenêtre de simulation.


---

## 2. Optimisation du code 

### 2.1 Optimisations techniques 

Les optimisations se concentrent sur les parties les plus coûteuses du programme, en particulier les boucles imbriquées de complexité **O(N²)**.

#### Exploitation de la symétrie du problème
- Le calcul des forces est réalisé par paires `(i < j)`.
- Chaque interaction est calculée une seule fois.
- Les accélérations des deux particules sont mises à jour simultanément.
- Cette optimisation divise presque par deux le nombre d’itérations dans la double boucle.

#### Suppression des racines carrées dans les collisions
- La condition `sqrt(dx² + dy²) < d` est remplacée par `dx² + dy² < d²`.
- Cela supprime totalement l’appel à `sqrt` dans la détection des collisions.

#### Optimisation du calcul gravitationnel
- Le terme `1 / r³` est réécrit sous la forme :
  - `invDist = 1 / sqrt(r²)`
  - `invDist³ = invDist * invDist * invDist`
- Cette écriture réduit le nombre de divisions et favorise les multiplications, moins coûteuses.

#### Introduction d’un softening
- Un terme de softening est ajouté dans `r²`.
- Cela évite les singularités numériques et supprime des branchements conditionnels.

#### Inlining et réduction de l’overhead
- Les fonctions critiques sont déclarées `static inline`.
- Les calculs sont intégrés directement dans les boucles internes afin d’éviter l’overhead des appels de fonctions.

#### Réduction des accès mémoire
- Les valeurs fréquemment utilisées sont stockées dans des variables locales.
- Les qualificatifs `restrict` et `const` sont utilisés pour aider le compilateur à optimiser l’utilisation des registres.

---

### 2.2 Justification des choix et tests réalisés 

#### Justification des choix
Les optimisations ont été choisies afin de :
- réduire le nombre d’instructions coûteuses (divisions, racines carrées),
- diminuer le nombre total d’itérations dans les boucles critiques,
- améliorer la localité mémoire,
tout en conservant un comportement numérique stable.

#### Tests réalisés
- Validation fonctionnelle par observation de la simulation SDL (mouvements et collisions cohérents).
- Mesure des performances à l’aide du compteur de cycles processeur (`rdtsc`) et du calcul des FPS.
- Comparaison avant / après optimisation dans les mêmes conditions d’exécution.
- Analyse du code assembleur généré (`-O3`) pour vérifier :
  - l’inlining effectif,
  - la réduction des divisions et des `sqrt`,
  - l’utilisation d’instructions SIMD et FMA.

---

## 3. Performance 

### Méthodologie
Les performances sont évaluées en comparant le code optimisé à un **code de référence non optimisé**.

Les mesures sont réalisées :
- sur la même machine,
- avec le même nombre de particules (`nbodies = 500`),
- sur la même durée de simulation,
- en mesurant le nombre de cycles CPU autour de l’appel à `simulate()`.

---

### Résultats et speed-up

- **Code de référence** :
  - Coût typique : 12 à 20 millions de cycles par itération
  - Pires cas : jusqu’à ~50 millions de cycles
  - Performances : ~100–150 fps

- **Code optimisé** :
  - Coût typique : 3 à 6 millions de cycles par itération
  - Pires cas observés : ~30 millions de cycles
  - Performances : ~400–700 fps

Le speed-up est calculé comme :
speed-up = cycles_code_reference / cycles_code_optimisé

Le speed-up observé est compris entre **3× et 5×**, ce qui montre une amélioration significative des performances par rapport au code initial.

---

## Conclusion
Le projet aboutit à une simulation N-body **fonctionnelle et optimisée**.  
Les optimisations mises en place réduisent fortement le coût en cycles CPU tout en conservant un comportement numérique correct. Les mesures de performance confirment un gain clair et mesurable, permettant un classement favorable selon le critère de speed-up par rapport au code de référence.

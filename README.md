# Fusionneur ARM académique

Ce projet porte sur le développement d'un sous-ensemble de fonctionnalités constituant un éditeur de lien capable
de fusionner plusieurs fichiers objets au format ELF pour des processeurs ARM Big Endian. Le résultat de la fusion est
un fichier relocatable pouvant être exploité lors de futures étapes de compilation.

## Structure du projet et principales fonctions

Le code source est divisé en deux modules séparant la logique de parsing de fichier ELF, et la logique de fusion.

- `src/ElfFile.c`: Implémente différentes fonctions de manipulation de fichiers ELF :
  - `ElfFileNew`: Lit un fichier ELF présent sur disque et en crée une représentation intermédiaire en mémoire qui sera manipulée lors des diverses autres opérations implémentée
  - `ElfFileEmptyNew`: Fait office de constructeur par défaut générant un fichier ELF minimal avec seulement son header configuré pour une architecture ARM32 BE.
  - `ElfFileDestroy`: Libère toute la mémoire utilisée par une strucutre `ElfFile`.
  - `ElfFileWriteToDisk`: Sérialise une structure `ElfFile` sur disque en respectant les contraintes d'alignement propres à chaque section.
  - `ElfFileDisplayHeader`, `ElfFileDisplaySections`, `ElfFileDisplayRelocations`, etc: Affichages divers.
- `src/Linker.c`: Regroupe la logique métier de l'édition de liens et l'implémentation du moteur de relocalisation
  - `MergeFiles`: Orchestrateur de la fusion. Initialise un `LinkerContext` représentant l'état interne du linker et exécute séquentiellement la fusion des sections, des symboles, la résolution des relocalisations
  - `LinkerMergeSections`: Fusionne l'ensemble des sections des deux fichiers en entrées tout en gardant trace de leurs mouvements via `LinkerContext::f1_sec_to_out_idx` et `LinkerContext::f2_sec_to_out_idx`
  - `GenerateMergedSymbolsTable`: Fusionne les tables de symboles en appliquant les règles de résolution de noms, tout en méttant à jour les de sections des symboles déplacés.
  - `LinkerProcessRelocations`: Itère sur l'ensemble des entrées de relocalisation (SHT_REL). Pour chaque entrée, elle identifie le symbole cible, calcule la valeur du patch et met à jour les métadonnées de relocalisation pour le fichier final.
  - `LinkerPatchRelocationBinary` Intervient sur les instructions ARM dans les buffers de données en implémentant les calculs spécifiques à chaque type;
- `include/`: Déclarations de fonctions
- `include/uthash.h`: Librairie externe permettant l'usage de tables de hachage.
- `tests/`: Tests unitaires du parser
- `linker_behavioural_tests`: Tests comportementaux du Linker.

## Principales structures de données utilisées

`ElfFile` Représentation mémoire d'un fichier ELF contenant les métadonnées de chaque objet (Section, Symbole, ...) ainsi que les données brutes. Permet d'effectuer toutes les manipulations en mémoire.

`SymbolsMap/SectionMap`: Tables de Hash utilisées pour faire correspondre les symboles(resp. section) de chaque fichier ensemble via leurs noms. L'usage de ces structures permet la recherche d'un élément en O(1) réduisant ainsi que la complexité de la correspondance de $O(n^2)$ vers $O(1)$

`LinkerContext`: État interne du Linker stoquant les résultats des calculs de chaque étape de la fusion (nouveaux numéros des sections et symboles, `SymbolsMap`, `SectionMap`, etc).

`MergeStrategy`: Enumération utilisé par la `SectionMap` permettant de décider de la stratégie de fusion à suivre. (Concaténation pour les sections `SHT_PROGBITS`, Ne garde qu'une seule instance pour `.comment` et `.ARM.attributes`, simple addition des tailles pour les sections `SHT_NOBITS`).

## Utilitaires développés

Deux programmes `ld` et `readelf` ont été conçus pour respectivement permettre de fusionner et inspecter des fichiers ELF.

Ils peuvent être compilés respectivement par les commandes suivantes, après configuration d'automake :

```bash
autoreconf -vif && ./configure
make ld
make readelf
```

## Mode d'emploi

Le fusionneur s'éxécute avec la commande

```bash
./ld -o [fichier_sortie] -f [fichier_entrée1] [fichier_entrée2]
```

L'utilitaire readelf permet d'inspecter les structures internes des fichiers ELF pour valider les étapes de parsing et de fusion.

Options disponibles :

- `-H, --header` : Affiche le header ELF.
- `-S, --section-table` : Affiche la table des sections.
- `-s, --symbols` : Affiche la table des symboles.
- `-r, --relocations` : Affiche les entrées de relocalisation.
- `-x, --hex-dump [section]` : Affiche le contenu hexadécimal d'une section spécifique.

## Tests

Tous les tests unitaires s'exécutent via la commande `make check`. Les tests comportementaux via le script `linker_behavioural_tests/run_tests.sh`.

| Test                                                             | Description                                                                                                                                                                                                                        |
|------------------------------------------------------------------|------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------|
| ExternFunctionCall_ShouldPass_WithProperOffsets                  | Vérifie qu'un appel à une fonction située dans un autre fichier est correctement relocalisé avec les bons offsets de section.                                                                                                      |
| ExternFunctionCallRecursive_ShouldPass_WithProperOffsets         | Valide la gestion des appels récursifs entre fichiers, assurant que les symboles sont résolus même en cas d'interdépendance.                                                                                                       |
| UnconditionalJump_ShouldPass_WithProperOffset                    | Teste le calcul du saut relatif (B/JMP) vers une adresse située dans une autre section fusionnée.                                                                                                                                  |
| DuplicateSymbolsGlobal_ShouldThrow_LinkerErrorDuplicateSymbol    | Vérifie que le linker détecte et refuse la fusion de deux fichiers définissant le même symbole global (conflit de nom).                                                                                                            |
| DuplicateSymbolsGlobalLocal_ShouldPass_SymbolsCoexist            | Assure qu'un symbole local peut porter le même nom qu'un symbole global sans provoquer d'erreur                                                                                                                                    |
| LinkWithItselfWithGlobals_ShouldThrow_LinkerErrorDuplicateSymbol | Test de sécurité empêchant de fusionner un fichier avec lui-même s'il contient des symboles globaux.                                                                                                                               |
| LinkWthItselfStaticSymbols_ShouldDuplicateTheSymbols             | Vérifie que les symboles statiques sont dupliqués ou renommés correctement lors d'une auto-fusion sans conflit.                                                                                                                    |
| TwoEmptyFiles_ShouldPass_WithValidElfFile                        | vérifie que la fusion de deux fichiers ELF vides produit un fichier ELF valide et minimal.                                                                                                                                         |
| UndefinedSymbols_ShouldPass_SymbolsStayUndefined                 | Garantit que le linker accepte les symboles restant indéfinis sans planter.                                                                                                                                                        |
| WeakVsStrongSymbol_ShouldPass_KeptStrongDefinition               | Valide la règle de priorité : un symbole fort doit écraser un symbole WEAK de même nom                                                                                                                                             |
| WeakVsWeakSymbols_ShouldPass_FinalSymbolMustBeWeak               | Vérifie que si deux symboles WEAK entrent en conflit, la première définition trouvée est conservée. **Remarque** : LE fichier traitant d'abord les symboles du deuxième fichier en paramètre, le définition choisie viendra de là. |
| WeakVsWeakSymbols_ShouldPass_KeepFirstDefinitionFound            | Vérifie que si deux symboles WEAK entrent en conflit, la première définition trouvée est conservée.                                                                                                                                |
| ElfFileNew_ValidElfFile_ReturnsSuccess                           | Test de base du parser : charge avec succès un fichier ELF 32-bit ARM Big Endian valide.                                                                                                                                           |
| ElfFileNew_TruncatedFile_ReturnsFileTooShort                     | vérifie que le parser renvoie une erreur propre si le fichier est coupé prématurément.                                                                                                                                             |
| InvalidMagic_ReturnsNotAnElfFile                                 | Sécurité : rejette les fichiers qui ne commencent pas par le nombre magique `0x7f 'E' 'L' 'F'`                                                                                                                                     |
| ElfFileNew_InsufficientSections_DoesNotCrash                     | Vérifie la stabilité du parser face à un fichier dont le header annonce des sections manquantes                                                                                                                                    |
| ElfFileNew_LittleEndian_ReturnsUnsupportedEndianness             | rejette explicitement les fichiers Little Endian (non supportés par ce projet).                                                                                                                                                    |
| ElfFileNew_NonARMMachine_ReturnsUnsupportedMachine               | Rejette explicitement les fichiers non ARM.                                                                                                                                                                                        |
| ElfFileNew_SectionOffsetBeyondFile_DoesNotCrash                  | détecte les offsets de sections incohérents pointant en dehors du fichier physique.                                                                                                                                                |
| ElfFileNew_CorruptedHeader_DoesNotCrash                          | Vérifie que le programme ne plante pas lors de la lecture d'un header contenant des valeurs aberrantes.                                                                                                                            |
| ElfFileNew_NonExistentFile_ReturnsIoError                        | renvoie une erreur IO si le chemin du fichier est invalide.                                                                                                                                                                        |
| ElfFileNew_ELF64_ReturnsUnsupportedClass                         | rejette les fichiers ELF 64-bit                                                                                                                                                                                                    |

## Fonctionnalités implémentées

- Parsing des fichiers ELF, ainsi que l'affichage des données les concernant.
- Fusion des sections.
- Résolution des symboles et gestion des conflits (Locaux, Weak et Global).
- Application des relocalisations.

## Fonctionnalités Manquantes

- Ne supporte actuellement que la fusion de deux fichiers, et pas plus en une seule exécution.

## Bugs connus

Aucun bug critique actuellement connu.

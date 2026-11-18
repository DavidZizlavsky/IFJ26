# IFJ26

Projekt do předmětů IFJ a IAL. Varianta zadání `TRP-izp`

> [!NOTE]
> Členové týmu:
> - **David Žižlavský** (xzizlad00) - vedoucí
> - **Michal Hlúch** (xhluchm00)
> - **Daniel Forman** (xformad01)
> - **Josef Jindra** (xjindrj00)

## Konvence

### Zdrojové soubory
Dle zadání se zdrojové soubory (`*.c` a `*.h`) musí nacházet v kořenovém adresáři nebo ve složce `src`. Z důvodu přehlednějšího repozitáře dává smysl je všechny ukládat do zmíněné složky. S tím tedy počítá i Makefile. Názvy souborů by měly obsahovat jen písmena abecedy, čísla a nebo podtržítka.

Dále musí obsahovat všechny zdrojové soubory název projektu a všechny autory daného souboru (viz [main.c](/src/main.c)). Způsob zápisu komentáře je dle `doxygen`.

### Názvy větví
Hlavní větev se nazývá `main`, není povoleno do ní pushovat kód. Místo toho se budou pro každou novinku vytvářet vlastní větve a ty se budou do hlavní větve dostávat přes pull requesty. Názvy vlastních větví dle konvence [zde](https://conventionalbranch.org)

### Commity
Malé commity, každý řeší jednu věc a po každém musí jít kód přeložit. Obsah zprávy bude anglicky a podle [Conventional Commits](https://www.conventionalcommits.org),
např. `feat(scanner): add string escape sequences`.

### Pull requesty
PR do `main` musí projít přes CI workflow.

### Konce řádků
Všechny soubory používají LF (vynuceno přes `.gitattributes`).

### Formát kódu
Formátování se spouští přes `make format` a zda je zformátováno prozradí `make format-check`

## Další informace
Projekt obsahuje jednoduchý CI workflow (GitHub Actions) pro ověření, zda lze kód přeložit, je zformátovaný a procházejí všechny jednotkové testy.

## Překlad
- `make` přeloží projekt do binárky `ifj26`
- `make clean` smaže binárku
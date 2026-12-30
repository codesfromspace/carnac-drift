# UNDERTOW

Temný dronový synťák pro M-VAVE FM-1. Upravená verze [Carnac OS 0.9.6](https://github.com/OwenKirby/carnac-os), kterou
napsal **OrbVorgis** (Owen Kirby). Zvuk, efekty, sekvencer i obrazovky jsou jeho práce. UNDERTOW není jeho vydání a
chyby v něm nehlaste jemu.

> **Stav: 0.1.1.** Prošlo testy a emulovaným FM-1 s oběma typy paměti. **Na skutečném FM-1 to zatím neběželo.**
> Instalace vlastního firmwaru je na vlastní riziko.

## Co je navíc

Podrž **HOME**, dole se ukáže, co které tlačítko dělá.

| Ovládání | Co dělá |
| --- | --- |
| HOME + KNOB 1 | **DRIFT** 0 až 127: zvuk sám pomalu bloudí (wavetable, filtr, ladění, reverb), každá vrstva jinak. Na nule hraje jako Carnac OS. Pamatuje se i po vypnutí. |
| HOME + PLAY | **HOLD** pro zvolenou vrstvu: tóny zní dál i po puštění kláves, další akord je vystřídá. Druhá vrstva hraje normálně. HOME přitom pomalu bliká. |
| HOME + REC | **MUTATE**: trochu pozmění zvuk zvolené vrstvy. |
| HOME + SAVE | **UNDO**: vrátí poslední mutaci, až osm zpátky. |
| HOME + OCT− / OCT+ | vrstva 1 / 2 (jako v Carnac OS) |

- **Osm temných zvuků** v patchích 32 až 39 a **čtyři performance** 9 až 12: BLACK PEAT, DEEP TOLL, SLOW ROT, TWIN EAR.
  Původní tovární zvuky zůstaly.
- **Oba typy paměti**: starší Puya (`0x856014`) i novější UC25HQ80 (`0xB36014`). Carnac OS 0.9.6 na novějším neukládá.
- **Rovnoměrně vytížená jádra**: znějící hlasy se mezi dvě jádra procesoru rozdělují za běhu. Jeden hlas v každé vrstvě
  (bas pod plochou) dřív počítalo jedno jádro samo; v emulátoru to je 49 % místo 74 % výkonu.
- **O 6 dB hlasitější výstup**, stejný jako LOUD v X0X. Omezovač zůstal.

Všechno ostatní popisuje [původní návod](docs/manual.md) (anglicky).

## Instalace

Balíček `.fwsc` je na větvi [`firmware`](../../tree/firmware). Vlny jsou v paměti zvlášť a jsou stejné jako v Carnac OS
0.9.6. Když po zapnutí svítí WAVES MISSING, otevři
[instalátor Carnac OS](https://owenkirby.github.io/carnac-os/install/), dej Find my FM1 a **Write the waves**. Ne
Install, to by UNDERTOW přepsalo.

## English

UNDERTOW is a modified Carnac OS 0.9.6 for the FM-1: DRIFT (slow aperiodic walks over scan, cutoff, tuning and reverb
send; off is Carnac OS), HOLD per layer, MUTATE with an eight-step UNDO, eight dark drone patches, support for
the newer units' UC25HQ80 flash and 6 dB more output. The chip fix is two lines in `src/hardware/synth_main_fm1.c`. The
sounding voices are dealt to the two cores for each run (`core1_set` in `src/dsp/synth_runtime.c`): one voice in each
layer no longer lands both on core 0. Not yet run on a real FM-1.

## Zdroj a licence

GPL-3.0-only, viz [LICENSE](LICENSE) a [LICENSING.md](LICENSING.md). Základ: Carnac OS (OrbVorgis), platforma
[X0X](https://github.com/charlesvestal/fm1-x0x) (Charles Vestal) a [Felucca](https://github.com/hugelton/Felucca) (Leo
Kuroshita). Historie commitů Carnac OS je zachovaná. Úpravy vznikly 30. 12. 2026 s pomocí Claude. UNDERTOW nemá nic
společného s M-VAVE.

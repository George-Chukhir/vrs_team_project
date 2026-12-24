Téma projektu:: NFC skrinka na výdaj tovaru s detekciou obsadenosti<br> 
Spoluautori: Heorhii Chukhir, Danylo Milkevych<br>
Potrebné vybavenie na vykonanie úlohy (tento zoznam slúži na realizáciu dvoch NFC buniek):<br>
1. Naša bežná STM32F303K6C8.<br>
2. Breadboard.<br>
3. Rozširujúca doska ST MB1161-A (SHIELD-M24SR-ADV) s dynamickým NFC tagom M24SR <br> 
4. 2 ks infračervené senzory na detekciu prítomnosti predmetu v bunke (1 senzor na každú bunku).<br> 
5. 2 ks fyzických tlačidiel (umiestnené na okraji každej bunky) – detekcia stavu dvierok. Keď je tlačidlo stlačené, dvierka sú zatvorené; keď je uvoľnené, dvierka sú otvorené.<br>
6. 4 ks LED diód na indikáciu stavu buniek (2 LED diódy na každú bunku):<br>
   - **LED 1 (stav dvierok / prístupu):** nesvieti = dvierka zatvorené (tlačidlo stlačené), trvalo svieti = dvierka otvorené (tlačidlo uvoľnené), bliká = bunka odomknutá cez NFC (čaká na otvorenie).<br>
   - **LED 2 (obsadenosť – IR senzor):** nesvieti = bunka voľná, trvalo svieti = bunka obsadená (detekovaný predmet).<br>
7. Odporové hodnoty by mali byť v rozmedzí 150–510 Ω, a to v rovnakom počte ako je počet LED diód. <br>

### Rozdelenie úloh

**Heorhii Chukhir:**
* **NFC a I2C komunikácia:** Implementácia komunikácie s doskou ST MB1161-A (čip M24SR) prostredníctvom zbernice I2C (vrátane spracovania prerušenia z pinu GPO) a vyčítavanie textových NDEF záznamov zapísaných smartfónom.
* **Spracovanie dát a prenos do PC:** Odosielanie načítaných identifikátorov používateľov z STM32 cez rozhranie UART do PC aplikácie (kde prebieha ich overenie oproti databáze).
* **Logika zámkov:** Prijímanie príkazov z PC cez UART a ovládanie výstupných pinov pre simuláciu odomknutia príslušnej bunky po úspešnej identifikácii (indikácia blikaním dverovej/prístupovej LED diódy).
* **PC klient, logovanie a správa zásielok (C++):** Vytvorenie konzolovej aplikácie na obojsmernú komunikáciu cez UART, priradenie časových pečiatok, logovanie prístupov do JSON súboru, zobrazovanie živého stavu buniek v konzole pri každej zmene (`DOOR: OPEN/CLOSED`, `ITEM: FREE/LOADED`, `LOCK: LOCKED/UNLOCKED`) a riadenie logiky zásielok (priraďovanie voľných buniek kuriérom, evidencia príjemcov a spracovanie stavu obsadenosti).

**Danylo Milkevych:**
* **Detekcia obsadenosti:** Integrácia a spracovanie signálov z dvoch infračervených senzorov (1 pre každú bunku) a implementácia logiky pre spoľahlivé vyhodnotenie prítomnosti predmetu v bunke (filtrovanie signálu).
* **Sledovanie stavu dverí:** Implementácia čítania stavu fyzických tlačidiel umiestnených na okraji každej bunky (stlačené = dvierka zatvorené, uvoľnené = dvierka otvorené) vrátane ošetrenia zákmytov (debouncing) a odosielanie správ o týchto udalostiach cez rozhranie UART do PC.
* **Vizuálna indikácia a hardvér:** Riadenie LED diód pre každú bunku (LED 1 pre stav dvierok/prístupu: zatvorené / otvorené / odomknuté blikaním; LED 2 pre obsadenosť: voľná / obsadená) a celkové zapojenie komponentov na breadboarde.

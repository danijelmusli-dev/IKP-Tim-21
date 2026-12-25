# Provera

Pre svakog scenarija pokreni nov `Broker.exe`, da red bude prazan i id-evi krenu od 1. Svaki program ide u svoj prozor. Broker se gasi sa `q` pa ENTER.

| Grupa | Ko | Kada |
|---|---|---|
| A1 do A6 | Deo A | Pre spajanja `part-a`; sa praznim fajlovima Dela B |
| Test reda | Deo B | Posle koraka 1, uputstvo u `part-b.md` |
| B1 do B5 | Deo B | Pre spajanja `part-b`; trebaju Broker i Producer |
| Z1 do Z3 | Zajedno | Posle spajanja oba dela |

## Deo A

| # | Koraci | Očekivano |
|---|---|---|
| A1 | Producer šalje poruke sa `HIGH`, `medium`, `LOW` i praznim prioritetom | Sve četiri `Accepted`, redom `[HIGH]`, `[MEDIUM]`, `[LOW]`, `[LOW]` |
| A2 | Producer šalje poruku sa prioritetom `URGENT` | `Rejected: Invalid priority 'URGENT'. Allowed: LOW, MEDIUM, HIGH`; sledeća ispravna poruka prolazi |
| A3 | Producer šalje prazan tekst | `Rejected: Message text is empty` |
| A4 | Dva Producer-a istovremeno, opcija 2 sa 5000 | Oba prijave 5000 prihvaćenih i 0 odbijenih |
| A5 | Više od 64 klijenta, jedan za drugim (komanda ispod tabele) | Svih 100 ispiše `Connected to broker`, jer se slotovi ponovo koriste |
| A6 | Ugasi Broker sa `q` dok su klijenti povezani | Broker se odmah završi; klijent pri sledećem zahtevu ispiše `Connection to broker lost.` |

Komanda za A5, u PowerShell-u iz korena repoa:

```powershell
1..100 | ForEach-Object { "0" | bin\Debug\Producer.exe }
```

## Deo B

| # | Koraci | Očekivano |
|---|---|---|
| B1 | Bez Consumer-a pošalji `LOW`, `MEDIUM`, `HIGH`, `LOW`, `HIGH`. Zatim Consumer, opcija 3 sa 5 | Id-evi redom 3, 5, 2, 1, 4 |
| B2 | Pošalji dve poruke. Consumer: opcija 1, pa opet 1 | Druga opcija 1 daje `Rejected: Previous message is not acknowledged` |
| B3 | Consumer preuzme poruku i ugasi se bez potvrde. Drugi Consumer: opcija 1 | Drugi Consumer dobije istu poruku, sa istim id-em |
| B4 | Consumer: opcija 1 na praznom redu, zatim Producer pošalje poruku | Consumer čeka i dobije poruku čim stigne |
| B5 | Pošalji dve `HIGH` i jednu `LOW`. Consumer preuzme jednu. Admin, zatim `ACK`, pa ponovo Admin | Prvo HIGH 1 spremna i 1 isporučena, LOW 1 spremna. Posle `ACK` HIGH 1 spremna i 0 isporučenih |

## Zajedno

**Z1. Gašenje dok Consumer čeka.** Consumer: opcija 1 na praznom redu, pa `q` u Brokeru. Broker se završi odmah, a Consumer ispiše `Connection to broker lost.`

**Z2. Stress test.** Kompajliraj `Release`, pokreni `bin\Release\Broker.exe`, pa u PowerShell-u iz korena repoa:

```powershell
$bin = "bin\Release"
New-Item -ItemType Directory -Force scratch | Out-Null
"2","10000","0" | Set-Content scratch\send.txt
"3","10000","0" | Set-Content scratch\receive.txt
"1","0" | Set-Content scratch\status.txt

$jobs = @()
1..2 | ForEach-Object { $jobs += Start-Process "$bin\Consumer.exe" -RedirectStandardInput scratch\receive.txt -RedirectStandardOutput "scratch\c$_.txt" -WindowStyle Hidden -PassThru }
1..2 | ForEach-Object { $jobs += Start-Process "$bin\Producer.exe" -RedirectStandardInput scratch\send.txt -RedirectStandardOutput "scratch\p$_.txt" -WindowStyle Hidden -PassThru }
$jobs | Wait-Process -Timeout 120

$ids = Get-Content scratch\c1.txt, scratch\c2.txt | Select-String '#(\d+) \[' | ForEach-Object { $_.Matches[0].Groups[1].Value }
"Received: $($ids.Count), unique: $(($ids | Sort-Object -Unique).Count)"
Start-Process "$bin\Admin.exe" -RedirectStandardInput scratch\status.txt -NoNewWindow -Wait
```

Očekivano: `Received: 20000, unique: 20000`, a Admin prikazuje nule u svim redovima.

**Z3. Curenje memorije.** U Visual Studio-u pokreni Broker preko Debug, otvori Diagnostic Tools i napravi Memory Snapshot. Pokreni Z2, pa napravi drugi snapshot. Broj i veličina alokacija moraju biti približno isti kao pre testa.

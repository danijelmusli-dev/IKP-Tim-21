# Pregled projekta

## Zadatak

Tema **2.c, Priority Message Queue**, doslovno iz `ProjektneTeme_2026.pdf`:

> Implementirati sistem u okviru kog poruke mogu biti različitog prioriteta. U ovom slučaju razlika u odnosu na FIFO pristup je to što Broker treba da da prednost za obradu poruka, onima sa višim prioritetom. Producer prilikom slanja poruke može, a ne mora dodeliti prioritet poruke,a ukoliko to ne uradi Broker treba automatski da mu dodeli default-ni prioritet koji je najniži. Treba podržati slučaj gde je prioritet nevalidan i u tom slučaju Broker treba da javi Produceru da je poruka odbijena i iz kog razloga. Prioriteti poruka treba da budu LOW, MEDIUM i HIGH, gde se prvo obrađuju HIGH, zatim MEDIUM i na kraju LOW. Nakon svakog uspešnog prijema poruke Broker treba da sortira poruke prvo po prioritetu,a zatim i po vremenu slanja. Administartorski process treba da ima mogućnost u svakom trenutku da pregelda brojno stanje poruka svakog prioriteta u redu kako bi se mogla roveriti validnost rada sistema. Poruka se uklanja iz reda tek nakon što Consumer javi Broker-u da je poruka primljena.

Iz teme 2.a, na koju se 2.c oslanja: Producer šalje akcijom SEND, Consumer preuzima akcijom RECEIVE i potvrđuje sa ACK, a brojno stanje se traži akcijom QUEUE_STATUS.

## Arhitektura

```
        DEO A: server i ulaz poruke      │   DEO B: red i isporuka poruke
                                         │
Producer ─SEND─► Broker: accept, niti,   │
                 provera prioriteta ─────┼─► PriorityQueue: HIGH, MEDIUM, LOW
                                         │        │
                 prosleđivanje zahteva ──┼─► Delivery: RECEIVE, ACK, STATUS ◄─► Consumer
                                         │                                  ◄─► Admin
```

Svi klijenti se povezuju na Broker preko TCP-a, port 20000. Adresa se zadaje kao argument programa (`Producer.exe 192.168.1.5`); bez argumenta je `127.0.0.1`.

Životni put poruke:

1. Producer upiše vreme slanja i pošalje `SEND`.
2. Broker proveri tekst i prioritet, dodeli `LOW` ako prioriteta nema, i pozove `queuePush`.
3. Red dodeli id i ubaci poruku na sortirano mesto. Poruka je **spremna** (`ready`).
4. Consumer pošalje `RECEIVE`. Red da prvu spremnu poruku i označi je kao **isporučenu, nepotvrđenu** (`inFlight`). Poruka je i dalje u redu.
5. Consumer pošalje `ACK`. Tek tada se poruka briše.
6. Ako se veza prekine pre `ACK`, poruka ponovo postaje spremna, na istom mestu u redu.

## Fajlovi

| Fajl | Deo | Sadržaj |
|---|---|---|
| `Common/Protocol.h` | A | Paketi, slanje, prijem, povezivanje, čitanje linije sa konzole |
| `Broker/Broker.h` | A+B | Ugovor između delova: strukture i potpisi funkcija |
| `Broker/Broker.cpp` | A | Server, niti, obrada `SEND`, gašenje |
| `Broker/PriorityQueue.cpp` | B | Red, sortiranje, sinhronizacija |
| `Broker/Delivery.cpp` | B | Obrada `RECEIVE`, `ACK`, `QUEUE_STATUS` i prekida veze |
| `Producer/Producer.cpp` | A | Slanje poruka i stress test |
| `Consumer/Consumer.cpp` | B | Preuzimanje i potvrda |
| `Admin/Admin.cpp` | B | Pregled stanja reda |

## Podela zahteva

| Zahtev | Deo |
|---|---|
| Slanje poruke sa prioritetom ili bez njega | A |
| Podrazumevani prioritet `LOW` | A |
| Odbijanje nevalidnog prioriteta sa razlogom | A |
| Sortiranje po prioritetu, pa po vremenu slanja | B |
| Isporuka HIGH, zatim MEDIUM, zatim LOW | B |
| Uklanjanje tek posle `ACK` | B |
| Administratorski pregled po prioritetu | B |

## Odluke i razlozi

| Odluka | Razlog |
|---|---|
| TCP | Poruka ne sme da se izgubi, a redosled zahteva i odgovora mora da se očuva |
| Nit po klijentu | Najjednostavnije; Consumer može da čeka na poruku, a ostali klijenti rade dalje |
| Consumer čeka kad je red prazan | Nit čeka na semaforu, pa nema aktivnog čekanja ni stalnog pitanja "ima li nešto" |
| Prioritet putuje kao tekst | Zadatak traži da Broker odbije nevalidan prioritet, pa on mora da dobije tačno ono što je korisnik uneo |
| Tri liste umesto jedne | Lista po prioritetu daje isti redosled kao jedan sortiran red, a ubacivanje je tipično O(1) jer nove poruke idu na kraj svoje liste |
| Vreme slanja upisuje Producer | Zadatak traži sortiranje po vremenu slanja, a ne po vremenu prijema |
| `ready` i `inFlight` odvojeno | Nepotvrđena poruka je i dalje u redu, pa Admin mora da je vidi |
| Jedna nepotvrđena poruka po Consumer-u | Pri prekidu veze tačno se zna koju poruku treba vratiti |

Ograničenja: tekst do 255 znakova, najviše 64 klijenta istovremeno, najviše 100.000 poruka u redu. Red je u memoriji; gašenjem Brokera poruke nestaju.

Poznato ponašanje:

- Ako Consumer pukne dok čeka na praznom redu, njegova nit to primeti tek kad stigne sledeća poruka. Poruka se tada vraća u red i ne gubi se.
- Ako su Producer-i na različitim računarima, redosled po vremenu slanja je tačan onoliko koliko su im satovi usklađeni.

## Instalacija

1. Visual Studio 2026 sa komponentom **Desktop development with C++**.
2. `git clone https://github.com/danijelmusli-dev/IKP-Tim-21.git`
3. Otvori `PriorityMessageQueue.slnx`, izaberi `x64`, pa Build Solution. Mora proći bez grešaka i upozorenja.

Projekti koriste podrazumevani toolset instalirane verzije (v145 u VS 2026). Otvaraju se i u VS 2022 verzije 17.14, bez izmena.

Pokretanje: prvo `bin\Debug\Broker.exe`, zatim ostali programi, svaki u svom prozoru.

## Redosled rada

| Korak | Deo A | Deo B |
|---|---|---|
| 0 | Zajednička osnova na `main` | Kloniranje i build |
| 1 | `Broker.cpp`, pa spajanje u `main` | `PriorityQueue.cpp`, proveren testom iz `part-b.md`; ne treba mu server |
| 2 | `Producer.cpp`, pa spajanje u `main` | `Delivery.cpp`, `Consumer.cpp`, `Admin.cpp` |
| 3 | Svi scenariji iz `testing.md` zajedno | Svi scenariji iz `testing.md` zajedno |

Deo B u koraku 1 ne zavisi od Dela A. Pre koraka 2 treba preuzeti `main`, da bi server i Producer bili dostupni.

## Git

- `main` se uvek kompajlira. Radi se na granama `part-a` i `part-b`.
- Jedan commit po celini, sa kratkom porukom na engleskom.
- Pre spajanja: `git fetch`, `git merge origin/main`, build bez upozorenja, provere iz `testing.md`.
- Zajednička zaglavlja i projektni fajlovi menjaju se samo uz dogovor, posebnim commit-om na `main`.

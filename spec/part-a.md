# Deo A: server i ulaz poruke

## Fajlovi i commit-i

Grana `part-a`. Piše se samo `Broker/Broker.cpp` i `Producer/Producer.cpp`.

1. `Add broker server` (`Broker.cpp`), pa spajanje u `main`
2. `Add producer` (`Producer.cpp`), pa spajanje u `main`

Funkcije iz Dela B koje A zove: `queueInit`, `queueDestroy`, `queuePush`, `handleReceive`, `handleAck`, `handleStatus`, `releasePending`. A nikad ne dira bravu i semafor reda, ni `pendingId`.

## `Broker.cpp`

**Pokretanje.** `WSAStartup`, `stopEvent` (manual reset), `queueInit`, listen soket na portu 20000, accept nit. Ako nešto ne uspe, ispiše se razlog i program se završava.

**Accept nit.** Prihvata veze i svakoj dodeljuje slot i nit. Ima 64 slota; slot je slobodan ako nema niti ili je njegova nit završena. Ako slobodnog nema, veza se odmah zatvara. Nit se završava kad se listen soket zatvori.

**Nit klijenta.** Prima pakete u petlji i prosleđuje ih:

| Paket | Poziv |
|---|---|
| `PACKET_SEND` | `handleSend` (A) |
| `PACKET_RECEIVE` | `handleReceive` (B) |
| `PACKET_ACK` | `handleAck` (B) |
| `PACKET_QUEUE_STATUS` | `handleStatus` (B) |
| ostalo | zatvara vezu |

Petlja se prekida kad `recvPacket` ili obrada vrati `false`. Zatim se jednom pozove `releasePending`, pa se zatvori soket.

**Obrada `SEND`.**

1. Prazan prioritet postaje `LOW`. `LOW`, `MEDIUM` i `HIGH` se prihvataju bez obzira na velika i mala slova. Sve ostalo se odbija sa razlogom.
2. Prazan tekst se odbija.
3. `queuePush`; ako vrati 0, odgovor je `Queue is full`.
4. Odgovor `ACCEPTED` sa id-em i dodeljenim prioritetom.

**Gašenje** (`q` pa ENTER), ovim redom:

1. `SetEvent(stopEvent)` budi niti koje čekaju na poruku.
2. Zatvori listen soket i sačekaj accept nit; posle toga nema novih klijenata.
3. Zatvori sve klijentske sokete; `closesocket` budi niti koje čekaju na `recv`.
4. Sačekaj svaku nit i zatvori njen handle.
5. `queueDestroy`, `CloseHandle(stopEvent)`, `DeleteCriticalSection`, `WSACleanup`.

**Sinhronizacija.** `slotsLock` štiti polje `socket` u slotu, jer soket mogu da zatvore i nit klijenta i glavna nit pri gašenju. Ko ga prvi zatvori, upiše `INVALID_SOCKET`, pa se nikad ne zatvara dva puta. Handle niti koristi samo accept nit, a glavna nit tek kad se accept nit završi, pa mu brava ne treba.

## `Producer.cpp`

```
Connected to broker at 127.0.0.1

1. Send message
2. Send N random messages
0. Exit
> 1
Text: pump failure
Priority (LOW, MEDIUM, HIGH or empty): high
Accepted: #1 [HIGH]
```

- Producer **ne proverava** prioritet; šalje tačno ono što je uneto. Odbijena poruka: `Rejected: <razlog>`.
- `sentAt` se upisuje neposredno pre slanja.
- Opcija 2 šalje N poruka sa slučajnim prioritetom, uključujući i poruke bez prioriteta. Na kraju ispiše vreme, broj prihvaćenih i odbijenih i zbir po prioritetu.
- Prekid veze: `Connection to broker lost.` i kraj programa.

## Gotovo je kad

- [ ] Build prolazi bez upozorenja, Debug i Release.
- [ ] Prolaze scenariji A1 do A6 iz `testing.md`.

## Pitanja za odbranu

**Zašto accept vraća nov soket?** Listen soket samo prima nove veze. Razgovor sa svakim klijentom ide preko njegovog soketa, pa niti ne smetaju jedna drugoj.

**Zašto postoji `recvAll`?** TCP je tok bajtova. Jedan `recv` može da vrati deo paketa ili delove dva paketa, pa se čita dok ne stigne tačno onoliko bajtova koliko paket ima.

**Zašto se zaglavlje i telo šalju jednim `send`?** Dva mala slanja zaredom mogu da čekaju jedno na drugo zbog Nagle algoritma i odložene potvrde. Jedan `send` to izbegava.

**Zašto prioritet proverava Broker?** Tako piše u zadatku, a server ionako ne sme da veruje klijentu.

**Zašto pri gašenju `closesocket`, a ne `shutdown`?** Na Windows-u `shutdown` ne budi nit koja već čeka na `recv`, pa se Broker ne bi ugasio dok je klijent povezan. `closesocket` prekida `recv` greškom 10053. Bezbedno je jer je accept nit već završena, pa isti broj soketa ne može dobiti nova veza.

**Šta ako padne jedan klijent?** `recv` u njegovoj niti vrati 0 ili grešku, nit vrati nepotvrđenu poruku u red i završi se. Ostali klijenti rade dalje.

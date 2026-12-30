# QViaggiaTreno

QViaggiaTreno è un front-end grafico a ViaggiaTreno, il servizio web di Trenitalia con informazioni in tempo reale sulla circolazione dei treni passeggeri.

È scritto utilizzando le librerie Qt 6 (>= 6.4)  e può essere eseguito sotto Linux, Windows e Mac

## Compilazione

Dipendenze: CMake, un compilatore C++17, Qt 6 (>= 6.4) con i moduli Core, Gui, Widgets, Network, Xml e Test.

* Debian/Ubuntu: `sudo apt install cmake g++ qt6-base-dev qt6-base-dev-tools`
* Arch: `sudo pacman -S cmake gcc qt6-base`
* Fedora: `sudo dnf install cmake gcc-c++ qt6-qtbase-devel`

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build
sudo cmake --install build
```

I test usano QtTest; in assenza di display impostare `QT_QPA_PLATFORM=offscreen`.

## Debug di rete

Avviando il programma con `-d` (o `--debug`) ogni richiesta HTTP e la risposta grezza ricevuta vengono scritte su stderr, utile per segnalare problemi dovuti a cambiamenti dei servizi.

```
qviaggiatreno -d
```

## Treni Italo

Quando ViaggiaTreno non conosce un treno (ad esempio un Frecciarossa/Italo non previsto dal suo servizio), la scheda del treno e la lista dei treni interrogano anche il servizio pubblico di Italo (`italoinviaggio.italotreno.com`) e ne mostrano lo stato, il ritardo e le fermate. Il servizio non è documentato e può cambiare o non essere più disponibile: in tal caso la scheda segnala che l'aggiornamento non è riuscito.

Anche i tabelloni delle stazioni (arrivi e partenze) integrano i dati di Italo in viaggio con quelli di ViaggiaTreno, con la stessa avvertenza. Se uno dei due servizi non risponde, la scheda mostra i dati dell'altro e segnala la parte mancante.

## Treni Arenaways

I treni della linea Cuneo–Savigliano (gestiti da Arenaways) non sempre sono presenti in ViaggiaTreno. Quando un treno non è noto a ViaggiaTreno, la scheda del treno e la lista dei treni lo cercano anche sul sito di Arenaways (`arenaways.it`). I tabelloni delle stazioni di Cuneo, Busca, Costigliole Saluzzo, Verzuolo, Manta, Saluzzo e Savigliano aggiungono i treni Arenaways della linea, sostituendo quelli già presenti per stessa corsa. Come per Italo, il servizio non è documentato: se non risponde, la scheda segnala la parte mancante.

## Mappe

Su entrambe le mappe, un doppio clic ingrandisce intorno al puntatore; la rotellina cambia livello ogni due scatti.

La mappa delle stazioni (menu QViaggiaTreno → "Mappa delle stazioni...") mostra le stazioni del catalogo su tessere OpenStreetMap, raggruppate in cluster secondo lo zoom. Un clic su una stazione apre la sua scheda; un clic su un cluster ingrandisce la mappa, oppure, a zoom elevato, mostra l'elenco delle stazioni raggruppate.

La mappa del percorso del treno mostra le fermate del treno, localizzate con il catalogo delle stazioni incluso nell'applicazione. Le tratte già percorse e quelle future sono colorate in modo diverso, e un marcatore indica l'ultimo rilevamento. Il tracciato ferroviario è richiesto al servizio OpenRailRouting; se il profilo predefinito non trova un collegamento o aggancia binari troppo lontani dalle fermate, viene riprovato con il profilo any-track. Se neanche questo trova un percorso utilizzabile, o il servizio non risponde, le tratte sono disegnate come linee rette.

Le coordinate delle stazioni sono integrate con dati © OpenStreetMap contributors, disponibili sotto la [Open Database Licence](https://www.openstreetmap.org/copyright). Le corrispondenze non certe restano invariate.

Le tessere della mappa vengono scaricate da internet e richiedono quindi una connessione attiva. Il tracciato ferroviario usa OpenRailRouting e, in caso di errore, ricorre alle linee rette.

## Ringraziamenti

Voglio ringraziare tutte le persone che hanno provato le varie versioni beta che ho messo a disposizione, segnalandomi bug o 
facendo suggerimenti. In particolare, senza togliere niente a nessuno, ringrazio:

* Eurocity, per aver verificato che qviaggiatreno si compila perfettamente anche sotto Mac OS X e per la compilazione di pacchetti per Mac
* Jack_A, per aver verificato che qviaggiatreno si compila sotto debian lenny
* msr.cooper per aver suggerito di usare due tonalità di giallo nella tabella delle partenze
* danny1984, trambvs, xyz per aver segnalato bug o difetti
* Il Max per avermi segnalato immediatamente l'esistenza di treni soppressi o parzialmente soppressi, permettendomi di individuare alcuni bug insidiosi

## Original author
fra74 (https://github.com/fra74)
## Original repo
http://svn.xp-dev.com/svn/qviaggiatreno/trunk/

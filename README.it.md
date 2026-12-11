# Telefono VoIP Stack

Usa lo schermo Tessera per fare e ricevere chiamate audio. Tocca un contatto per chiamare, guarda chi è disponibile e rispondi da qualsiasi pagina.

![Il riquadro Contatti telefono in quattro formati su Tessera](docs/screenshots/dashboard.png)

Sul Waveshare ESP32-P4 da 10,1 pollici, lo stesso riquadro **Contatti telefono** appare in quattro formati. Ogni riquadro mostra i contatti che entrano nello spazio disponibile. La schermata mostra gli stati in tempo reale di 15 contatti dimostrativi.

## Prima di iniziare

- Installa [VoIP Stack](https://github.com/n-IA-hane/esphome-intercom) in Home Assistant.
- Configura uno schermo Tessera con microfono, altoparlante e PSRAM. Controlla che sia online nell'integrazione ESPHome dello stesso Home Assistant.
- Lo schermo deve raggiungere il centralino sulla rete locale per le chiamate (SIP e RTP) e la rubrica (LDAP). Tessera usa Internet per scaricare il plugin e le dipendenze di compilazione.

## Installazione

1. In Tessera apri **Plugin > Aggiungi con un link**. Scegli **Release** e incolla `https://github.com/n-IA-hane/tessera-voip-phone`. Per provare la versione di sviluppo scegli **Prova un branch** e scrivi `dev` nel campo **Branch**.
2. Seleziona **Leggi il plugin**, controlla i dettagli, scegli lo schermo e conferma l'installazione. Attendi che Tessera compili e installi il firmware e che lo schermo si ricolleghi.
3. In Home Assistant apri **Impostazioni > Dispositivi e servizi > VoIP Stack**. Cerca l'account SIP dello schermo e verifica che sia connesso. Home Assistant invia le credenziali del telefono tramite l'API ESPHome già presente sullo schermo.
4. Apri **Disposizione** sullo schermo scelto in Tessera, aggiungi il riquadro **Plugin > Contatti telefono** e salva. Assegna al riquadro qualche riga per vedere più contatti.

Il plugin include il telefono e la suoneria. Tessera compila tutto senza modifiche manuali allo YAML o altri repository da scaricare a mano. **Puoi ricevere chiamate anche prima di aggiungere il riquadro.** Aggiungere o spostare il riquadro cambia solo la disposizione. Per rimuovere il telefono disinstalla il plugin dallo schermo e attendi l'aggiornamento del firmware.

## Come si usa

- Tocca un nome per chiamare. Tocca **+N** per scorrere tutta la rubrica. Se il riquadro mostra solo lo stato della linea, toccalo per aprire la rubrica.
- Durante la chiamata il popup mostra l'interlocutore, i comandi e la durata. La chiamata compare anche nella barra in alto.
- Nelle impostazioni del telefono trovi lo stato della linea, **Risposta automatica** e **Non disturbare**.
- **Non registrato** indica che il telefono non è registrato al centralino. Controlla la connessione ESPHome e l'account SIP. **Nessun contatto** indica che il telefono è registrato ma la rubrica è vuota.

## Rispondere a una chiamata

Quando chiama Reception, il nome compare sopra la pagina aperta. Tocca **Rispondi** o **Rifiuta**.

![Chiamata in arrivo da Reception con i comandi Rispondi e Rifiuta](docs/screenshots/incoming-call.png)

## Aprire la rubrica completa

Tocca **+12** nel riquadro 2×2 per vedere gli altri dodici contatti insieme ai tre già visibili. La freccia in alto a sinistra riporta alla dashboard.

![I 15 contatti con gli stati in tempo reale, tra cui Squilla, In attesa e In chiamata](docs/screenshots/contacts.png)

## Compatibilità

Il telefono usa i dispositivi audio dello schermo. La rubrica contiene fino a 64 voci. Il telefono richiede lo stato in tempo reale di un massimo di 16 contatti. La cancellazione dell'eco dipende dallo schermo. Le chiamate sono solo audio.

Le chiamate in arrivo sono state provate sul Waveshare ESP32-P4 da 10,1 pollici. Per il Guition JC4880P443 è stata verificata solo la generazione dei sorgenti ESPHome. Gli altri modelli con l'hardware necessario non sono stati provati.

Tessera usa la lingua dell'editor per la pagina del plugin e quella del firmware per lo schermo. Il plugin è disponibile in inglese e in italiano. Quando manca una traduzione, Tessera mostra il testo inglese.

La versione di [ESPHome VoIP Stack](https://github.com/n-IA-hane/esphome-voip-stack) inclusa nel plugin è indicata in [VOIP_STACK_VERSION](components/VOIP_STACK_VERSION).

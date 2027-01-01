# Sonix Player V1 Final 1.9.7

## Português
Organização e usabilidade, sem mexer em áudio, CarPlay, Bluetooth ou streaming.

- **Conexões** substitui o bloco DAC na tela inicial (continuam exatamente seis blocos). Dentro: DAC USB, Bluetooth, Receptor Bluetooth, Celular/CarPlay, AirPlay, DLNA, Transferência de arquivos, SonixLink e Wi-Fi. Streaming continua separado. Essas entradas saíram de Mais para não duplicar.
- **Celular / CarPlay**: fluxo guiado com dois QR explícitos (Wi-Fi do V1 e depois o player), navegador separado do modo Amperfy. Android: só pelo navegador; Android Auto não foi testado e não é afirmado.
- **Troca automática CarPlay ↔ transferência de arquivos**: ligar um desliga o outro com aviso. Se houver envio ou download em andamento, nada é interrompido: o aparelho avisa e recusa.
- **Manual do usuário offline** (Mais → Manual do usuário), 16 capítulos em PT-BR e EN, um leitor de texto leve carregado só quando aberto. Botões "?" em CarPlay, AirPlay, DLNA, DAC, SonixLink, Transferência, Tag Manager, Conexões, Subsonic, Aparência e Audiobooks levam ao capítulo certo; Voltar retorna à tela de origem.
- **Podcasts**: o título não é mais cortado pelos três ícones; a ajuda fica nas configurações e na tela vazia (nenhum ícone novo).
- **Central de Audiobooks**: card Continuar ouvindo (capa, porcentagem, tempo restante, um toque para retomar), Minha estante (Em andamento, Não iniciados, Concluídos, Biblioteca, Autores, Séries), atalhos para capítulos, marcadores, sobre o livro e ajustes de audição. Usa o banco de progresso, capítulos e marcadores já existentes; só a duração dos arquivos é memorizada quando tocam pela primeira vez.

### Limitações
- Porcentagem e tempo restante só aparecem quando todos os arquivos do livro já tocaram uma vez; antes disso, livros em várias partes mostram "Parte x/y".
- Testado no emulador 240 × 320 (nativo e WASM) e nos testes automáticos. **Não foi validado no V1 físico**: troca CarPlay ↔ transferência com hardware Wi-Fi, consumo de bateria e fluidez real dependem do aparelho. Nenhum ganho de autonomia é declarado.
- O ícone do Manual reaproveita o de Livros.
- Em medição no emulador, CPU ociosa e memória não aumentaram em relação à 1.9.6 (ver relatório).

## English
Organization and usability; audio, CarPlay, Bluetooth and streaming are untouched.

- **Connections** replaces the DAC tile on the home screen (still exactly six tiles). Inside: USB DAC, Bluetooth, Bluetooth receiver, Phone/CarPlay, AirPlay, DLNA, File transfer, SonixLink and Wi-Fi. Streaming stays separate. Those entries left More to avoid duplicates.
- **Phone / CarPlay**: guided flow with two explicit QR steps (the V1 Wi-Fi, then the player) and the browser kept apart from Amperfy mode. Android works through the browser only; Android Auto was not tested and is not claimed.
- **Automatic CarPlay ↔ file transfer switch**: turning one on turns the other off with a message. An upload or download in progress is never interrupted: the device says so and refuses.
- **Offline user manual** (More → User manual), 16 chapters in PT-BR and EN, read by one lightweight text reader loaded only when opened. "?" buttons on CarPlay, AirPlay, DLNA, DAC, SonixLink, Transfer, Tag Manager, Connections, Subsonic, Appearance and Audiobooks open the right chapter; Back returns to the screen of origin.
- **Podcasts**: the title is no longer cut off by the three header icons; help lives in the settings and the empty state (no new icon).
- **Audiobook center**: Continue listening card (cover, percent, time left, one-tap resume), My shelf (In progress, Not started, Finished, Library, Authors, Series), shortcuts to chapters, bookmarks, book info and listening settings. It reuses the existing progress, chapter and bookmark storage; only each file's length is remembered the first time it plays.

### Limitations
- Percent and time left appear only once every file of a book has played; until then multi-part books show "Part x/y".
- Tested in the 240 × 320 native and WASM emulators and the automated suites. **Not validated on a physical V1**: CarPlay ↔ transfer switching on real Wi-Fi hardware, battery and real-world fluidity need the device. No battery-life gain is claimed.
- The Manual icon reuses Books' artwork.
- Measured in the emulator, idle CPU and memory did not rise compared with 1.9.6.

[Versão anterior / Previous version 1.9.6](https://github.com/brunocddias-wq/sonix-player-v1-final/releases/tag/1.9.6)

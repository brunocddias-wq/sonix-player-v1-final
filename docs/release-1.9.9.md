# Sonix 1.9.9

## Português
- **Correção do receptor Bluetooth (DAC via Bluetooth):** o receptor segurava o PCM enquanto o iPhone estava conectado, e músicas locais falhavam com "Device or resource busy". Agora o receptor devolve a saída quando uma reprodução local pede (se o celular não estiver tocando), sem bloquear a interface, e só a retoma quando o celular volta a tocar. O áudio passou a aceitar vários donos de saída (AirPlay, Listen Together, receptor Bluetooth). Log com dono do PCM e tempos.
- **Tabela de back guards** ampliada de 16 para 48 (19 telas registram e as últimas perdiam o guard).
- **Idiomas:** removidos Deutsch, Nederlands, Polski, Русский, Українська e 日本語. Ficam Português BR, English, Español, Français e Italiano. Limite de chaves do idioma: 3072.
- **Manual, uma explicação por função:** o "?" de cada tela abre o capítulo daquela função (AirPlay, DLNA, Listen Together, Pastas de rede, Rádio, SoundCloud, Tidal, Qobuz, Bluetooth, Wi-Fi, SonixLink, Transferência, Notas, Cofre, Livros, Gravador, Game Boy, Equalizador, PEQ, MSEB, Campo sonoro, Crossfeed, Balanço, Filtros, Fade, Volume máximo, Last.fm, ListenBrainz, Listas, Estatísticas, Pesquisar, Navegar, Escanear, Idioma, Bateria, Plugins, Sobre, Logs, Imagem de boot, Ícones, Fundo, Tema Custom, Central, Teclado, Botões e outros). Antes vários dividiam o mesmo capítulo.
- O índice do Manual (Mais → Manual) mostra só as visões gerais; os capítulos por função abrem pelo "?".
- Títulos encurtados para caber no leitor; "Primeiros passos" atualizado com a nova ordem de Conexões.

## English
- **Manual, one explanation per function:** the "?" on each screen opens that function's own chapter instead of a shared one. The Manual index lists only the overviews.

## Limitações
- A correção do receptor foi validada só por compilação e testes automáticos; a sequência real local → DAC Bluetooth → iPhone → local ainda exige teste no V1 físico.
- Validado no emulador; não validado no V1 físico.

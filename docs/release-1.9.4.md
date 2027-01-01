# Sonix 1.9.4 - consistencia de layout dos menus

Partiu da 1.9.3. A 1.9.3 forcava o Mais (e o Musica, quando um nome era longo) para lista larga mesmo nos temas de grade.

## Regra unica (gridpage.c)
- Tema de grade: todos os menus de navegacao (Inicio, Musica, Streaming, Audiobooks, DAC, Mais) ficam em grade de 2 colunas.
- Tema de lista: todos ficam em lista (Streaming, Mais, DAC, Musica, Audiobooks); a decisao vem de `profile_list_menu()` em todos os menus (Wi-Fi/Audiobooks/DAC usavam regras diferentes).
- Nome longo nunca troca grade por lista: quebra em ate 2 linhas (3 no maximo) entre palavras, todos os blocos da pagina ganham a mesma altura e a pagina rola. Sem reticencias nem palavra cortada; se uma palavra nao cabe ao lado do icone (Graphite), a pagina inteira empilha icone sobre nome.
- Configuracoes, formularios e listas de faixas continuam como sao (lista).
- Tambem corrigido: Musica/Audiobooks em temas de lista ("Estatisticas", "Nenhum audiobook em andamento.") e DAC em lista nos temas de lista.
- Mantidos: 14 temas, Grande/Compacto, fundo do Orbit, icone do CarPlay.

## Testes
- `tests/ui/test_tools_pages.c`: Mais na V1 agora exige grade de 2 colunas, rolagem e nome inteiro ou quebrado.
- Suites de UI (streaming, browser grid, iconset, liquidglass, statusbar, corners, musicsettings, qobuz, soundcloud, subsonic, tidal, jellyfin, networkmusic) passam.
- Falham igual na 1.9.2/1.9.3 (pre-existentes): `carplay` (link `tr`), `albumgrid-ui`, `radio-ui`.
- MIPS e WASM: GitHub Actions.

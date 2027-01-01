# Sonix 1.9.3 (candidata) - correcoes do aparelho fisico

- Menu Mais: limite de 16 entradas do registro de temas (gridpage) subiu para 24 paginas/32 tiles, com aviso em vez de descarte silencioso; Mais passa a ser lista larga de uma coluna (nomes completos, linhas de 54 px Grande / 46 px Compacto, rolagem). Musica e Streaming usam lista larga so quando um nome seria cortado. Configuracoes ja e lista e nao mudou.
- CarPlay: icone proprio no tamanho de Wi-Fi/Bluetooth/AirPlay (antes 16 px).
- Orbit: fundo padrao cinza-chumbo com degrade azul-petroleo discreto; wallpaper do cartao SD continua valendo. Liquid Glass/Prisma mantem a arte original.
- Mantidos: 14 temas, menu Aparencia, Grande/Compacto, personalizacao avancada, layout principal.

## Testes
- Local: `make tools-ui` e suites de UI (streaming, browser grid, iconset, liquidglass, statusbar, qobuz, soundcloud, subsonic, tidal, jellyfin...) passam.
- Falham tambem na 1.9.2 (pre-existentes): `carplay` (link: `tr`), `albumgrid-ui`, `radio-ui`.
- MIPS e WASM: rodar pelo GitHub Actions (`build-tempotec-v1.yml`, `web-emulator-pages.yml`).

## Publicar via OTA (somente apos validar no aparelho)
1. Conferir os Actions verdes e testar o binario MIPS no V1.
2. Actions > build-tempotec-v1 > Run workflow com `build_ref` = commit aprovado e `publish_release_tag` = 1.9.3.
3. Nao mexer na release 1.9.2.

# Sonix 2.0.0 (candidata, pré-lançamento)

NÃO é a versão estável: a 1.9.12 continua sendo a Latest até o teste no V1 físico.

## Incluído
- Base oficial TempoTec atualizada de 1.3 para 1.4 (upstream #598).
- Upstream: Audiobookshelf (#627), YouTube Music (#582, #599, #601), Subsonic (#596), DLNA (#591, #592), Jellyfin (#585), podcasts (#593, #630), teclas e gestos (#602, #607, #618), DAC USB (#556, #621, #624), LDAC (#628), MP4 (#595), fundo Liquid Glass (#594), sons de energia (#605).
- Mantidos: CarPlay local/offline, Bluetooth multimídia e receptor, PEQ, 14 temas, manual contextual (ⓘ), ícones pelo SD, exclusões do mix/Last.fm, audiolivros, OTA. Listen Together continua removido. Cinco idiomas.
- YouTube Music: a chave de acesso é obtida em tempo de execução; nenhuma chave no repositório (segredo opcional `YTMUSIC_API_KEY` no CI).

- Também portado do upstream 1.8.1 (merge de 3 vias a partir da 1.7.8; nossa versão mantida onde havia conflito): passo do volume, visualizadores Pulse Lines e Tape Deck + MicroEQ, conjunto de ícones SimpleDark (exemplo), pesquisa, Tidal, testes de DAC USB.

## Não incluído
- Coreano (#597) e vietnamita (#611): por decisão do Bruno, sem idiomas novos (ficam 5).
- Fonte MiSans opcional por download: mantivemos a fonte embutida.

## Voltar à 1.9.12
Instale o v1.upt da release 1.9.12 pelo mesmo caminho da atualização manual.

## Pendente
Teste no V1 físico (áudio, CarPlay, Bluetooth, YouTube Music, Audiobookshelf). Suíte completa não foi rodada nesta candidata.

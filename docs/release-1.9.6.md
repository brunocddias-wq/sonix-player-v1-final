# Sonix Player V1 Final 1.9.6

## Português
Aplicar ou desfazer uma aparência agora atualiza a interface de uma só vez. Os 14 visuais e os ajustes individuais foram preservados.

Em 13 operações no emulador WASM de 240 × 320, em comparação com a 1.9.5, o tempo mediano de aplicação caiu de **103,83 para 31,17 ms**. A interface passou de quatro atualizações globais para uma por operação. A mediana de alocações e realocações do LVGL caiu de 23.301 para 6.198.

O congelamento relatado no V1 físico não foi reproduzido. A causa permanece em investigação e a validação no aparelho está pendente.

## English
Applying or undoing a look now refreshes the interface once. All 14 looks and individual settings remain available.

Across 13 operations in the 240 × 320 WASM emulator, median application time fell from **103.83 to 31.17 ms** compared with 1.9.5. Global refreshes dropped from four to one per operation. Median LVGL allocations and reallocations fell from 23,301 to 6,198.

The reported device freeze could not be reproduced. Its cause remains unknown and hardware validation is pending.

[Versão anterior / Previous version 1.9.5](https://github.com/brunocddias-wq/sonix-player-v1-final/releases/tag/1.9.5)

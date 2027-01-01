# Sonix Player V1 Final 1.9.5 — revisão completa da interface

## Temas e personalização
- Lista única com os 14 temas (Escuro, Claro, Tokyo Night, Amber, OLED, Vidro líquido, Custom, Orbit, Prisma, Studio, Mono, Slate, Pearl, Grafite), sem separação artificial.
- Personalização avançada › "Combinar estilo": paleta, papel de parede, ícones, formato dos cartões e disposição (grade/lista) combináveis de forma independente, com pré-visualização ao vivo e "Restaurar padrão do tema". Ex.: fundo Orbit + ícones do Escuro + layout Studio.
- Todas as opções anteriores preservadas (atalhos, só ícones, tamanho dos ícones, gestos, tom dinâmico, ocultar bordas, fundo, transparência, brilho, bootlogo). Preferências persistem após atualização/reinício (slots antigos continuam legíveis).

## Tamanho e consistência
- Grande e Compacto agora diferem de forma clara em todos os temas e menus (Grande 56 px / Compacto 42 px nas linhas; Compacto usa tiles horizontais e fonte menor). Grade continua grade, lista continua lista.
- Regras centralizadas de linhas, cartões, fontes e áreas de toque; altura acompanha o conteúdo.
- "Toque para sortear" → "Mix aleatório" (mesma posição/função).

## Defeitos corrigidos
- Contornos dos cartões só nos cantos: agora o aro é desenhado por dentro em todas as bordas; ocultar bordas muda só a pintura, não a geometria.
- "Plano de fundo"/"Padrão", "Bootlogo personalizado"/"Nenhum" e switch sobre "Menu principal: só ícones": rótulo, valor e switch têm áreas próprias; textos longos quebram linha.
- "Audiobo…" cortado no Compacto (Slate) corrigido.

## Não alterado
Áudio, CarPlay, Bluetooth e streaming.

## Limitações conhecidas
- O papel de parede só é renderizado sob a paleta Vidro líquido (arquitetura existente).
- Algumas telas de Configurações só atualizam o formato dos cartões ao reabrir.
- Idiomas além de PT-BR/EN mostram as chaves novas sem tradução.

## Instalação
Anexos: `v1.upt` e `v1_md5.txt`. A versão 1.9.4 permanece disponível para retorno.

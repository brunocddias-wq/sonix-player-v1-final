# Sonix 1.9.14 (experimental, manual install only)

Base oficial TempoTec 1.4 (a mesma da 1.9.13 e da Sonix 1.8.1 do mr-f0xx, que funcionou no V1 físico), com o conteúdo da 2.0.0 e estas otimizações de tamanho:

- fonte bold.otf removida (a fonte padrão atende os títulos);
- emulador Game Boy/GBC removido por completo (código, atalhos, bancos GB/GBC-Database, textos e manual);
- japanese.otf, japanese-bold.otf e korean.otf removidas (cerca de 7,85 MB); a fonte padrão MiSans é o fallback e fontes opcionais continuam podendo ser escolhidas em <SD>/Fonts; livros japoneses usam japanese.otf de <SD>/.local/fonts se existir, senão a fonte padrão;
- correção upstream mr-f0xx #633: volume e avançar/retroceder voltam a repetir continuamente ao segurar a tecla (teste de regressão input-hold incluído);
- segurar o dedo num arquivo abre as opções; Wi-Fi mostra Conectando/Conectado/Falha na conexão no cartão da rede.

Sem release, sem OTA. Para voltar: v1.upt da 1.9.12.

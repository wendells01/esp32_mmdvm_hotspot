# BrandMeister para o hotspot TFT comercial de 1,9″

Edição experimental e não oficial do [ESP32 MMDVM Hotspot de PD2EMC e PD8JO](https://github.com/javastraat/esp32_mmdvm_hotspot/tree/956b31b2e764741ad96e3bb5b8a6bf9934f47ddb), sob a [licença original de uso não comercial](LICENSE). Os créditos e os avisos de terceiros do projeto original continuam válidos.

## Antes de instalar

Esta edição se destina ao ESP32-S3 comercial com tela ST7789 de 320 × 170, encoder e bateria, perfil `tft-commercial`. Verifique o hardware, faça uma leitura integral da flash original e guarde o arquivo junto com a versão do modem e os parâmetros de calibração. Compare o backup com uma segunda leitura. Não publique o backup, que pode conter credenciais.

Há descrições divergentes do particionamento de fábrica no projeto original. A tabela deste projeto usa dois slots de 6 MiB. **Não aplique a imagem OTA sobre um firmware de vendedor sem identificar o layout e o modelo.** A imagem USB completa inclui bootloader, partições e seleção OTA. Uma gravação completa pode apagar configurações. Não há atualização do STM32 incluída nesta edição.

## O que muda

- Na primeira configuração, escolha DMR e o servidor BrandMeister. Use a senha de hotspot, separada da chave de gestão de TGs. O servidor reserva é opcional. Aceita masters numerados `NNNN.master.brandmeister.network`, o hub padrão e o endereço HAMNET incluído na lista de origem. Porta UDP 62031. Endereços arbitrários de outras redes não são aceitos.
- Apenas DMR e Off ficam disponíveis. Não há player pelo navegador, encaminhamento UniversalMesh, POCSAG ou integração com o Radioamador Brasil. MQTT e WireGuard continuam opcionais. As outras placas e os scripts de distribuição multimodo do projeto original não são alvos desta branch. Parte das estruturas e rotinas compartilhadas ainda existe no código.
- Em **DMR Mode**, o atalho Brasil seleciona o grupo regional 724 do catálogo. Diagnóstico mostra o último tempo de resposta ao ping, sessões, datagramas ignorados e os oito eventos de rede mais recentes. A idade é relativa ao tempo ligado. O histórico fica em RAM.
- Os contadores da recepção distinguem lacunas de sequência, quadros de silêncio inseridos e descartes na fila do modem. Não some os três como se fossem perdas independentes. BER e histórico de chamadas continuam no painel original.
- O buffer adaptativo vem desligado. Quando habilitado, após três chamadas limpas com pelo menos 50 quadros de voz cada, o preenchimento inicial passa de 360 para 240 ms. Uma chamada com lacunas, silêncio ou descarte faz a seguinte voltar a 360 ms. O primeiro preenchimento de silêncio acompanha o buffer aplicado. Os próximos mantêm superquadros de 360 ms.
- Com várias redes salvas o hotspot tenta primeiro as visíveis, priorizando a última utilizada dentro de cada grupo. As redes ocultas continuam disponíveis. A seleção manual prevalece. O hotspot não procura outra rede durante uma chamada para substituir uma conexão que continua ativa.
- O perfil **Auto** no menu Power ou na administração web usa desempenho em USB e equilibrado na bateria. O padrão de novas instalações é Auto e um minuto de inatividade para apagar a tela. Perfis e tempos salvos continuam valendo. As leituras periódicas da API não mantêm o processador em frequência máxima. A detecção de USB usa a estimativa original da placa.
- Para notificações, configure o bot e o chat em **Telegram Config**. Em **Watch List**, adicione o indicativo ou número do TG e marque Telegram. A lista original avisa apenas sobre chamadas que o aparelho recebe, não avisa sobre o próprio indicativo e limita avisos repetidos do mesmo item a um a cada 30 minutos.

## Compilação e verificação

Na raiz do repositório, com PlatformIO e as dependências de platformio.ini disponíveis, execute

```sh
pio run -e tft-commercial -j 2
python3 test/verify_bm_image.py .pio/build/tft-commercial
c++ -std=c++17 -I. test/test_bm_tft.cpp -o /tmp/bm-test && /tmp/bm-test
node test/bm_web.cjs
```

O teste de navegador exige Playwright e Chromium. A variável opcional CHROMIUM_PATH indica um navegador local. O teste usa fragmentos reais da página e uma API simulada. Ele não testa a entrega das páginas pelo ESP32.

Os binários do projeto original em `firmware/` continuam sendo multimodo. A versão modificada é identificada por `_BM_TFT_BETA`. O canal dedicado fica em `bm-ota/` nesta branch. Não existe versão estável desta edição.

## Ensaios pendentes na unidade física

1. Comparar partidas frias e reconexão em USB e bateria, com o roteador de casa e o celular.
2. Confirmar conexão com master e reserva, recuperação após perda de Wi-Fi e recusa de senha. Validar o comportamento com a rede móvel sem internet.
3. Verificar início e fim da fala nos dois sentidos, BER, perda, portadora durante pausas e atrasos de rede com o adaptativo desligado e ligado.
4. Conferir rotação, botão, tela apagada, acionamento na chamada, tensão, consumo e tempo de bateria. Nenhuma autonomia foi estimada sem medições.
5. Validar notificações do Telegram, acesso ao painel, atualização e recuperação com backup. Fazer um teste contínuo de 24 horas antes de uso regular.

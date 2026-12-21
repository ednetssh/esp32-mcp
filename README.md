# ESP32-MCP: até 12 saídas com nome e pino editáveis por voz e pelo navegador

Firmware para **ESP32-S3** que comanda até 12 saídas, como um ventilador e luzes, de duas formas:

- **Por voz:** integrado ao Xiaozhi, por meio de ferramentas MCP (WebSocket), com uma ferramenta para cada saída ativa.
- **Pelo navegador:** por uma página web que fica no próprio IP da placa, na rede local, com botões de ligar/desligar e uma tela de ajustes para trocar Wi-Fi, token, pinos e nomes.

As 4 saídas originais (ventilador, luz da sala, luz do quarto e luz da cozinha) já vêm ativas nos GPIOs 2, 4, 18 e 5. Outras 8 saídas podem ser ativadas, renomeadas e ligadas a outros pinos pela página de ajustes, sem regravar o firmware.

O Wi-Fi e o código do Xiaozhi são configurados pelo celular e ficam salvos na memória da placa. **Nenhuma senha ou token fica no código deste repositório.**

## O que a placa faz

| Recurso | Como funciona |
| --- | --- |
| Até 12 saídas configuráveis | Cada saída tem nome, pino e estado ativa/desativada salvos na flash da placa. As 4 originais já vêm ativas; as demais começam desativadas. Ao energizar a placa, tudo começa desligado. |
| Controle por voz | Registra uma ferramenta MCP para cada saída ativa, usando o nome editado na descrição. As 4 originais mantêm `fan_control`, `living_room_lights_control`, `bedroom_lights_control` e `kitchen_lights_control`; as extras usam `output_5_control` até `output_12_control`. `all_devices_control` liga ou desliga todas as ativas. |
| Página de controle | `http://IP-DA-PLACA/` mostra somente as saídas ativas, com o nome e o GPIO de cada uma, e liga/desliga individualmente ou todas juntas. |
| Página de ajustes | `http://IP-DA-PLACA/config` permite trocar o Wi-Fi e o código do Xiaozhi, além de ativar/desativar cada saída, escolher o GPIO e editar o nome. |
| Modo de configuração | Cria a rede Wi-Fi temporária `ESP32-MCP-Setup` (sem senha) e a página `http://192.168.4.1`. |

## Pinos e saídas

| Saída | Nome padrão | GPIO padrão | Situação de fábrica |
| --- | --- | --- | --- |
| 1 | Ventilador | 2 | Ativa |
| 2 | Luz da sala | 4 | Ativa |
| 3 | Luz do quarto | 18 | Ativa |
| 4 | Luz da cozinha | 5 | Ativa |
| 5 a 12 | Saída 5 até Saída 12 | 6, 7, 8, 9, 10, 11, 12 e 13 | Desativadas; podem ser ativadas e configuradas |

- O **botão de configuração** usa o GPIO 0 (botão **BOOT** da placa). Ele não aparece como saída.
- Nome, GPIO e estado ativa/desativada de cada saída ficam salvos na memória da placa. O que não foi alterado continua no padrão.
- Pinos liberados para as saídas: **1, 2, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 21, 39, 40, 41, 42 e 47**.
- Ficam de fora os pinos reservados: 0 (BOOT), 3, 45 e 46 (strapping), 19 e 20 (USB nativo), 26 a 37 (flash/PSRAM), 38 e 48 (LED RGB de algumas placas) e 43/44 (serial).
- Cada saída ativa precisa usar um GPIO diferente. Pode haver até 12 saídas ativas.
- A saída em **HIGH (3,3 V)** liga e em **LOW** desliga.

As saídas são sinais lógicos. Para lâmpadas e ventilador ligados à rede elétrica, é necessário usar módulos de relé ou outro driver adequado. Não ligue cargas diretamente nos pinos da placa.

### Ativar mais saídas e editar os nomes

1. Abra `http://IP-DA-PLACA/config` no celular ou no computador ligado à mesma rede.
2. Na seção **Saídas, pinos e nomes**, marque **Ativa** na saída desejada, escolha o **GPIO** e digite o **nome** (até 24 letras; acentos são aceitos).
3. Repita para quantas saídas quiser, respeitando um GPIO diferente para cada saída ativa.
4. Toque em **Salvar saídas (sem reiniciar)**. As mudanças valem na hora, sem reiniciar e sem precisar preencher Wi-Fi ou token: a página inicial e o Xiaozhi passam a mostrar somente as saídas ativas, com os novos nomes.
5. Use o botão **Testar** ao lado de cada saída ativa para ligar e desligar o pino na hora e conferir a ligação (LED, relé). Se nada acontecer, confira o fio no GPIO indicado.

O botão **Salvar e reiniciar** continua existindo para gravar Wi-Fi, senha ou token do Xiaozhi.

Os nomes não podem conter aspas nem barra invertida. Nome em branco volta ao padrão ("Saída 5", "Saída 6" etc.). Para desativar uma saída, desmarque **Ativa** e toque em **Salvar saídas**; o nome e o pino escolhidos ficam guardados para quando ela for reativada.

### Para automações (API local)

| Endereço | Para que serve |
| --- | --- |
| `GET /api/state` | Estado atual de todas as chaves: `fan`, `l1`, `l2`, `l3` e `o5` até `o12` (1 ligado, 0 desligado). |
| `GET /api/outputs` e `POST /api/outputs` | Consulta e salva somente as 12 saídas (nome, GPIO e ativação, no campo `outputs`), sem Wi-Fi, token nem reinício. O POST devolve a lista atualizada com a mesma estrutura do GET. |
| `GET /api/set?r=fan&v=1` | Liga (`v=1`) ou desliga (`v=0`) uma saída ativa pela chave (`fan`, `l1`, `l2`, `l3`, `o5` até `o12`). |
| `GET /api/all?v=1` | Liga (`v=1`) ou desliga (`v=0`) todas as saídas ativas. |
| `GET /api/config` e `POST /api/config` | Consulta e salva Wi-Fi, token, senha e, opcionalmente, a lista `outputs` com nome, GPIO e ativação de cada saída. |

## Esquemas de ligação

Os desenhos também estão na pasta [`docs`](docs), em PNG e SVG, para abrir em tamanho grande ou editar. Os esquemas ilustram as 4 saídas originais; para as saídas extras, repita a mesma ligação usando o GPIO escolhido no lugar do pino de exemplo.

### LEDs direto nos pinos (teste ou painel indicador)

![Esquema de ligação de LEDs no ESP32-S3](docs/esquema-leds-esp32.png)

Cada LED precisa de um resistor em série:

**GPIO da saída → resistor de 220 Ω a 330 Ω → ânodo (+) do LED → cátodo (-) → GND**

- Vale para qualquer GPIO liberado, inclusive as saídas extras. As 4 originais usam GPIO 2, 4, 18 e 5.
- A saída em HIGH (3,3 V) acende; em LOW, apaga.
- O cátodo é o lado chanfrado ou reto do LED. O GND é comum a todos os LEDs.
- Use 220 Ω para LED azul, verde ou branco; 330 Ω para vermelho e amarelo.
- Cada LED precisa do seu próprio resistor. Nunca ligue LED sem resistor nem lâmpadas da rede elétrica direto nos pinos.

### Relés para lâmpadas e ventilador

![Esquema de ligação do módulo de relés ao ESP32-S3](docs/esquema-reles-esp32.png)

| Sinal | Onde ligar |
| --- | --- |
| GPIO de cada saída ativa (padrão: 2, 4, 18 e 5) | IN1, IN2, IN3 e IN4 do módulo (até 12 canais no total) |
| VCC do módulo | Polo positivo de uma fonte externa de 5 V; para 4 relés, use no mínimo 1 A |
| GND do módulo | GND do ESP32 e polo negativo da fonte externa (terra comum) |
| FASE da rede | COM do relé de cada carga |
| NO do relé | Um dos fios da lâmpada ou do ventilador |
| Outro fio da carga | NEUTRO da rede |

- Use o borne **NO** (normalmente aberto) e deixe o **NC** sem ligação. O contato fecha quando o relé é acionado.
- O firmware aciona o relé com **HIGH (3,3 V)**. Use um módulo ativo em HIGH e que aceite sinal de 3,3 V. Se o seu módulo for ativo em LOW, ele funciona invertido até ajustar o código ou a chave de nível do módulo.
- Confira a tensão e a corrente máximas do módulo. O motor do ventilador puxa mais corrente na partida e precisa de margem.
- Para usar as saídas extras, acrescente mais canais de relé (por exemplo, um segundo módulo de 4 ou 8 canais). Some o consumo das bobinas e escolha a fonte externa de 5 V com corrente suficiente.

> **Atenção:** a rede elétrica de 127/220 V pode matar. Desligue o disjuntor antes de mexer. Sem prática com alta tensão, chame um eletricista. Relé, fios e emendas da rede devem ficar dentro de caixa fechada, longe das mãos e da placa do ESP32. Nunca aplique 5 V nos pinos GPIO.

## Estrutura do repositório

```text
.
├── .github/workflows/build.yml   Compilacao automatica no GitHub Actions
├── docs/                         Esquemas de ligacao em PNG e SVG
├── ESP32-MCP/
│   └── ESP32-MCP.ino             Firmware principal
└── libraries/
    └── xiaozhi-mcp/              Biblioteca de conexao MCP usada pelo sketch
```

## Compilar pelo GitHub Actions

Todo envio para o branch `main` dispara a compilacao automatica, e tambem da para iniciar manualmente:

1. Abra a aba **Actions** do repositorio.
2. Entre em **Compilar firmware ESP32-MCP** e use **Run workflow** se quiser compilar sem alterar arquivos.
3. Ao final, baixe o artefato **ESP32-MCP-firmware** da executacao. Ele traz os arquivos gerados pelo compilador para gravar na placa.

O ambiente usado no GitHub e o mesmo que compilou com sucesso neste projeto:

- Placa: **ESP32S3 Dev Module** (`esp32:esp32:esp32s3:CDCOnBoot=cdc`)
- Nucleo ESP32: `3.3.12`
- Bibliotecas: `ArduinoJson 7.4.3`, `WebSockets 2.7.2` e `xiaozhi-mcp`

## Compilar e gravar localmente

### Pelo Arduino IDE

1. Instale o pacote de placas **esp32 by Espressif Systems** na versao 3.3.12.
2. Instale as bibliotecas **ArduinoJson** (7.4.3) e **WebSockets** (2.7.2).
3. Copie a pasta `libraries/xiaozhi-mcp` deste repositorio para a pasta de bibliotecas do Arduino.
4. Abra `ESP32-MCP/ESP32-MCP.ino` e selecione a placa **ESP32S3 Dev Module**.
5. Ative **USB CDC On Boot** nas opcoes da placa, para o Monitor Serial funcionar.
6. Compile e envie para a placa escolhendo a porta COM correspondente.

### Pela linha de comando

Com o `arduino-cli` instalado e as bibliotecas acima disponiveis:

```powershell
arduino-cli compile --fqbn "esp32:esp32:esp32s3:CDCOnBoot=cdc" --libraries libraries ESP32-MCP
```

Para gravar, troque `COM7` pela porta que aparecer com a placa conectada:

```powershell
arduino-cli upload -p COM7 --fqbn "esp32:esp32:esp32s3:CDCOnBoot=cdc" ESP32-MCP
```

A porta pode mudar conforme o conector USB usado na placa (USB nativo ou a porta serial UART).

## Primeira configuracao

1. Ligue a placa. Sem configuracao salva, ela cria a rede Wi-Fi **`ESP32-MCP-Setup`**, sem senha.
2. No celular, conecte nessa rede. Se aparecer aviso de "sem internet", escolha **manter conectado**.
3. Abra **http://192.168.4.1** no navegador.
4. Escolha a sua rede de casa de **2,4 GHz** (o ESP32 nao conecta em redes de 5 GHz), digite a senha e cole o endereco ou o codigo do Xiaozhi gerado no painel.
5. Toque em **Salvar e conectar**.

A placa reinicia e entra na rede de casa. A rede `ESP32-MCP-Setup` some, o que e normal. O endereco IP novo aparece na tela do roteador ou no Monitor Serial, a 115200 baud, na linha `[WiFi] Conectado. IP:`.

Se a placa nao conseguir conectar no Wi-Fi salvo, ela abre o modo de configuracao sozinha.

## Usar no dia a dia

- **Voz:** fale com o Xiaozhi normalmente, pedindo para ligar ou desligar o ventilador ou uma luz pelo nome que aparece na página. Depois de salvar um nome novo em **Salvar saídas**, a placa já registra a ferramenta com esse nome, sem reiniciar.
- **Navegador:** na mesma rede de casa, abra `http://IP-DA-PLACA/` no celular ou no computador.
- **Trocar o código do Xiaozhi, o Wi-Fi, os pinos ou os nomes:** na página de controle, toque em **Ajustes**. Lá também existe o botão **Abrir modo configuração**.

### Reabrir o modo de configuracao pela placa

Com a placa ligada, segure o botao **BOOT** por cerca de 1,5 segundo logo nos primeiros 3 segundos apos ligar ou reiniciar. Ela cria a rede `ESP32-MCP-Setup` de novo. O portal fica aberto por ate 10 minutos se nada for salvo e depois a placa reinicia.

## Onde ficam os dados sensiveis

O nome e a senha do Wi-Fi, o codigo do Xiaozhi e a configuracao das saidas (nomes, pinos e ativacao) ficam gravados apenas na memoria flash da placa, na area de configuracoes do firmware. Eles nao sao enviados para o GitHub.

Ao contribuir, nunca inclua senhas, tokens reais ou dados da sua rede em codigo, exemplos, prints ou descricoes de issues.

## Contribuicoes

Sugestoes, correcoes e melhorias sao bem-vindas. Abra uma issue descrevendo a ideia ou o problema e envie um pull request quando quiser propor a mudanca.

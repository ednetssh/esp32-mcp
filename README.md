# ESP32-MCP: ventilador e três luzes por voz e pelo navegador

Firmware para **ESP32-S3** que comanda um ventilador e três luzes (sala, quarto e cozinha) de duas formas:

- **Por voz:** integrado ao Xiaozhi, por meio de ferramentas MCP (WebSocket).
- **Pelo navegador:** por uma página web que fica no próprio IP da placa, na rede local, com botões de ligar/desligar e uma tela de ajustes.

O Wi-Fi e o código do Xiaozhi são configurados pelo celular e ficam salvos na memória da placa. **Nenhuma senha ou token fica no código deste repositório.**

## O que a placa faz

| Recurso | Como funciona |
| --- | --- |
| Ventilador, luz da sala, luz do quarto, luz da cozinha | Saídas digitais que ligam e desligam os módulos ligados à placa. Ao energizar a placa, tudo começa desligado. |
| Controle por voz | Registra as ferramentas `fan_control`, `living_room_lights_control`, `bedroom_lights_control`, `kitchen_lights_control` e `all_devices_control` no servidor MCP do Xiaozhi. |
| Página de controle | `http://IP-DA-PLACA/` mostra o estado atual e liga/desliga cada aparelho. |
| Página de ajustes | `http://IP-DA-PLACA/config` permite trocar o Wi-Fi e o código do Xiaozhi sem usar o modo de configuração. |
| Modo de configuração | Cria a rede Wi-Fi temporária `ESP32-MCP-Setup` (sem senha) e a página `http://192.168.4.1`. |

## Pinos usados

| Saída | GPIO | Observação |
| --- | --- | --- |
| Ventilador | 2 | Sinal lógico de 3,3 V |
| Luz da sala | 4 | Sinal lógico de 3,3 V |
| Luz do quarto | 18 | Sinal lógico de 3,3 V |
| Luz da cozinha | 5 | Sinal lógico de 3,3 V. O GPIO 19 seria o padrão do projeto original, mas foi trocado porque o USB nativo do S3 usa os GPIOs 19 e 20. |
| Botão de configuração | 0 | É o botão **BOOT** da placa |

As saídas são sinais lógicos. Para lâmpadas e ventilador ligados à rede elétrica, é necessário usar módulos de relé ou outro driver adequado. Não ligue cargas diretamente nos pinos da placa.

## Esquemas de ligação

Os desenhos também estão na pasta [`docs`](docs), em PNG e SVG, para abrir em tamanho grande ou editar.

### LEDs direto nos pinos (teste ou painel indicador)

![Esquema de ligação de LEDs no ESP32-S3](docs/esquema-leds-esp32.png)

Cada LED precisa de um resistor em série:

**GPIO 2, 4, 18 ou 5 → resistor de 220 Ω a 330 Ω → ânodo (+) do LED → cátodo (-) → GND**

- A saída em HIGH (3,3 V) acende; em LOW, apaga.
- O cátodo é o lado chanfrado ou reto do LED. O GND é comum aos quatro LEDs.
- Use 220 Ω para LED azul, verde ou branco; 330 Ω para vermelho e amarelo.
- Nunca ligue o LED sem resistor e não ligue lâmpadas da rede elétrica direto nos pinos.

### Relés para lâmpadas e ventilador

![Esquema de ligação do módulo de relés ao ESP32-S3](docs/esquema-reles-esp32.png)

| Sinal | Onde ligar |
| --- | --- |
| GPIO 2, 4, 18 e 5 | IN1, IN2, IN3 e IN4 do módulo de relés |
| VCC do módulo | Polo positivo de uma fonte externa de 5 V (mínimo 1 A para os quatro relés) |
| GND do módulo | GND do ESP32 e polo negativo da fonte externa (terra comum) |
| FASE da rede | COM do relé de cada carga |
| NO do relé | Um dos fios da lâmpada ou do ventilador |
| Outro fio da carga | NEUTRO da rede |

- Use o borne **NO** (normalmente aberto) e deixe o **NC** sem ligação. O contato fecha quando o relé é acionado.
- O firmware aciona o relé com **HIGH (3,3 V)**. Use um módulo ativo em HIGH e que aceite sinal de 3,3 V. Se o seu módulo for ativo em LOW, ele funciona invertido até ajustar o código ou a chave de nível do módulo.
- Confira a tensão e a corrente máximas do módulo. O motor do ventilador puxa mais corrente na partida e precisa de margem.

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

- **Voz:** fale com o Xiaozhi normalmente, por exemplo pedindo para ligar ou desligar o ventilador ou uma das luzes. Ele usa as ferramentas MCP registradas pela placa.
- **Navegador:** na mesma rede de casa, abra `http://IP-DA-PLACA/` no celular ou no computador.
- **Trocar o codigo do Xiaozhi ou o Wi-Fi:** na pagina de controle, toque em **Ajustes**. La tambem existe o botao **Abrir modo configuracao**.

### Reabrir o modo de configuracao pela placa

Com a placa ligada, segure o botao **BOOT** por cerca de 1,5 segundo logo nos primeiros 3 segundos apos ligar ou reiniciar. Ela cria a rede `ESP32-MCP-Setup` de novo. O portal fica aberto por ate 10 minutos se nada for salvo e depois a placa reinicia.

## Onde ficam os dados sensiveis

O nome e a senha do Wi-Fi e o codigo do Xiaozhi ficam gravados apenas na memoria flash da placa, na area de configuracoes do firmware. Eles nao sao enviados para o GitHub.

Ao contribuir, nunca inclua senhas, tokens reais ou dados da sua rede em codigo, exemplos, prints ou descricoes de issues.

## Contribuicoes

Sugestoes, correcoes e melhorias sao bem-vindas. Abra uma issue descrevendo a ideia ou o problema e envie um pull request quando quiser propor a mudanca.

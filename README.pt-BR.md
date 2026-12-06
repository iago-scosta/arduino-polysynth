# Sintetizador polifônico baseado em Arduino

Um teclado musical de 12 teclas feito com Arduino Uno/Nano, com **4 vozes simultâneas**, **3 oitavas**, **formas de onda ajustáveis**, efeito **chorus** e **gravador de melodias** que guarda o que você tocou, inclusive o timbre, na EEPROM.

O áudio é gerado direto pelo microcontrolador, sem módulos de som: um PWM rápido no Timer1 produz o sinal, que vai por um cabo de áudio de 3,5 mm a uma caixa de som externa.

![Foto do projeto montado](docs/images/project-photo.png)


---

## Recursos

- **Polifonia de 4 vozes**: (ao apertar uma quinta tecla, a nota mais antiga dá lugar à nova.)
- **3 oitavas**: central (padrão), uma abaixo e uma acima.
- **Forma de onda contínua**: um potenciômetro percorre seno → triângulo → serra → quadrada.
- **Chorus**: cada nota usa dois osciladores, e um segundo potenciômetro controla a desafinação entre eles (até cerca de 3 %).
- **Brilho**: um terceiro potenciômetro suaviza a onda, de brilhante a escura.
- **Gravador**: grave até 100 notas, com acordes e notas sobrepostas, e reproduza. A melodia fica salva ao desligar.
- **Timbre gravado**: a melodia toca sempre com o som que tinha quando a gravação começou, mesmo que você gire os potenciômetros depois.
- **Depuração pelo Monitor Serial** (9600 baud).

---

## Materiais

| Qtd. | Item                                                                |
| ---- | ------------------------------------------------------------------- |
| 1    | Arduino Uno ou Nano (ATmega328)                                     |
| 12   | Botões ou teclas (7 brancas e 5 pretas)                             |
| 2    | Botões extras para gravar/tocar e troca de oitava (foram usados switches de teclado mecânico, mas qualquer botão serve) |
| 3    | Potenciômetros (ex.: 10 kΩ lineares)                                |
| 1    | Cabo de áudio de 3,5 mm (plugue em uma ponta, ligado direto ao Arduino) |
| 1    | Caixa de som externa amplificada, com entrada de 3,5 mm             |
| 1    | Carcaça impressa em 3D (veja abaixo)                                |
| 3    | Knobs para os potenciômetros (opcional)                             |
| 2    | Keycaps de teclado de PC (opcional)                                 |
| —    | Fio para as ligações diretas entre as peças (prefira jumpers macho-macho ou macho-fêmea) |


## Carcaça impressa em 3D

Os arquivos da carcaça (STL/STEP) estão disponíveis aqui:

**[Baixar os arquivos 3D](https://www.printables.com/model/305419-arduino-piano-sound-board), de Dsk001**

**Os modelos 3D foram projetados para outro projeto, então foi preciso fazer modificações, como cortar/derreter novos furos e liberar espaço interno.**

![Carcaça impressa em 3D](docs/images/case.webp)


---

## Ligações


![Diagrama de ligações](docs/images/wiring-diagram.png) **apenas como referência: no projeto real não foi usada protoboard**

### Teclas (12)

Cada tecla liga o pino ao **GND**. O código usa `INPUT_PULLUP`, então não são necessários resistores.

| Nota | Pino | | Nota | Pino |
|---|---|---|---|---|
| Dó | 2 | | Dó# | 3 |
| Ré | 4 | | Ré# | 5 |
| Mi | 6 | | Fá# | 8 |
| Fá | 7 | | Sol# | 10 |
| Sol | A3 | | Lá# | 12 |
| Lá | 11 | | | |
| Si | 13 | | | |

### Botões de controle

| Botão | Pino | Ligação |
|---|---|---|
| GRAVAR | A4 | outro lado ao GND |
| TOCAR | A5 | outro lado ao GND |

### Potenciômetros

Extremos em **5V** e **GND**, terminal central na entrada analógica.

*Se, no projeto montado, o potenciômetro se comportar ao contrário do esperado, troque o 5V e o GND.*

| Pino | Controla |
|---|---|
| A0 | Forma de onda (seno → triângulo → serra → quadrada) |
| A1 | Desafinação do chorus |
| A2 | Brilho (lado do 5V = brilhante, lado do GND = escuro) |

### Saída de áudio

A saída vai direto a um cabo de áudio de 3,5 mm. A outra ponta do cabo é ligada a uma caixa de som externa amplificada.

```
Pino 9 do Arduino (OC1A) ───── plugue 3,5 mm, ponta (tip)
GND do Arduino           ───── plugue 3,5 mm, corpo (sleeve)
```

- Com plugue estéreo, dá para ligar o pino 9 à ponta (esquerdo) e ao anel (direito) para ter som nos dois canais.
- O sinal é uma saída PWM que fica em cerca de 2,5 V DC em repouso. Caixas amplificadas costumam tolerar isso, mas se você ouvir um estalo ao conectar ou notar um zumbido, um capacitor de 1 a 10 µF em série (+ no lado do Arduino) elimina a componente contínua.

---

## Como usar

**Potenciômetros, da esquerda para a direita:**

*Forma de onda (quadrada -> serra -> triângulo), Chorus, Brilho (corte de agudos / passa-baixas)*

### Botões

Os dois botões respondem a **clique curto** e **clique longo** (segurar por 0,8 s).

| Botão | Clique curto | Clique longo |
|---|---|---|
| **GRAVAR** | Sobe uma oitava | Começa a gravar / para e salva |
| **TOCAR** | Desce uma oitava | Começa a reproduzir / interrompe |

- As oitavas vão de −1 a +1 e param nos extremos (não dão a volta). Ao ligar, o teclado começa na oitava central.
- A troca de oitava vale a partir da próxima nota e também funciona durante a gravação.
- Durante a reprodução, o clique curto muda só a oitava do teclado.

### Gravando e reproduzindo

1. Faça um **clique longo em GRAVAR**. A gravação começa e o timbre atual dos potenciômetros é registrado.
2. Toque a melodia, com acordes e trocas de oitava se quiser.
3. Faça outro **clique longo em GRAVAR** para parar e salvar na EEPROM.
4. Faça um **clique longo em TOCAR** para reproduzir. Outro clique longo interrompe.

Ao terminar a reprodução, o teclado volta ao som dos potenciômetros.

---

## Limites e detalhes técnicos

| Item | Valor |
|---|---|
| Vozes | 4 |
| Faixa de notas | aproximadamente 131 Hz a 988 Hz (3 oitavas) |
| Gravação | até 100 notas (200 eventos de "apertou" e "soltou") |
| Resolução de tempo | 20 ms |
| Tempo máximo entre dois eventos | 5,1 s |
| Taxa de áudio | 31372,5 Hz, PWM de 8 bits |

**Como o áudio é gerado:** o Timer1 roda em PWM *phase-correct* de 8 bits, sem prescaler. A cada ciclo do PWM, uma interrupção soma as 4 vozes (dois osciladores por voz, lidos de uma tabela de onda de 256 pontos) e atualiza o `OCR1A`. Um envelope de ataque e liberação evita estalos.

**Volume:** como as 4 vozes são somadas sem distorcer, cada nota sozinha sai mais baixa. Compense no volume da caixa de som.

**Memória:** a gravação fica na EEPROM e sobrevive ao desligamento. Gravações feitas por versões anteriores do código não são compatíveis e são ignoradas, sem apagar nada até a próxima gravação.

---

## Instalação

1. Instale a [Arduino IDE](https://www.arduino.cc/en/software).
2. Clone este repositório ou baixe o código:
   ```bash
   git clone https://github.com/iago-scosta/arduino_polysynth.git
   ```
3. Abra `polyphonic_synth/polyphonic_synth.ino` na Arduino IDE.
4. Selecione a placa (Arduino Uno ou Nano) e a porta.
5. Faça o upload.
6. *(Opcional)* Abra um Monitor Serial a 9600 baud para ver as teclas, os botões e os valores dos potenciômetros.

Para desligar as mensagens de depuração, mude `DEBUG` para `false` no início do código.

---

## Estrutura de pastas

```
.
├── polyphonic_synth/
│   └── polyphonic_synth.ino    # sketch do Arduino (todo o firmware)
├── docs/
│   └── images/                 # imagens usadas neste README
├── README.md                   # documentação (inglês)
├── README.pt-BR.md             # documentação (português)
└── LICENSE                     # texto da licença GNU GPL v3
```

A Arduino IDE exige que a pasta do sketch e o arquivo `.ino` tenham o mesmo nome, então mantenha-os como estão.

---

## Ajustes no código

Os parâmetros ficam no início do arquivo.

| Constante | Para que serve |
|---|---|
| `LONG_PRESS_MS` | Tempo para o clique longo (padrão 800 ms) |
| `ATTACK_STEP` / `RELEASE_STEP` | Velocidade de subida e descida do volume de cada nota |
| `RADIUS_MAX` | Intensidade máxima da suavização do brilho |
| `POT_MIN` / `POT_MAX` | Faixa real lida dos potenciômetros (útil se o seu não chega aos extremos) |
| `DEBOUNCE_KEY_MS` / `DEBOUNCE_BUTTON_MS` | Filtro de ruído dos contatos |
| `DEBUG` | Liga ou desliga as mensagens no Monitor Serial |

---

## Solução de problemas

- **Sem som:** confira a ligação do cabo (pino 9 na ponta, GND no corpo), a entrada selecionada na caixa de som e o volume dela.
- **Botão se comporta como apertado o tempo todo:** na inicialização, o Monitor Serial mostra o estado de A4 e A5. Em repouso devem mostrar `1`. Se mostrar `0`, o botão está em curto ou sem o outro lado ligado ao GND.
- **Som estranho ou notas faltando com 4 teclas:** pode ser limite do processador. Tente reduzir o brilho ou a desafinação e relate nas *issues*.
- **Potenciômetros oscilando:** aumente `POT_THRESHOLD` ou confira se os extremos estão em 5V e GND.

---

## Galeria

| | |
|---|---|
| ![Legenda 1](docs/images/gallery-1.jpeg) | ![Legenda 2](docs/images/gallery-2.jpeg) |
| ![Legenda 3](docs/images/gallery-3.jpeg) | ![Legenda 4](docs/images/gallery-4.jpeg) |

*Algumas imagens mostram uma bateria e um amplificador interno. Eu os removi do projeto por falta de espaço.*

---

## Licença

Este projeto é licenciado sob a **GNU General Public License v3.0 (GPL-3.0)**. Veja o arquivo `LICENSE` para o texto completo.


Arquivos 3D de Dsk001, licenciados sob a **Creative Commons (Internacional 4.0)**.

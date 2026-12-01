# Kamiwaza 60 FPS — DLL

Shadow `dwmapi.dll` for *Kamiwaza: Way of the Thief* (UE4.27.1, `Kamiwaza.exe`)
that switches the game to 60 FPS at load time. The exe on disk is left
untouched.

## Como funciona

O port roda a lógica do jogo em *fixed step*: cada tick usa um delta fixo, e o
código converte segundos ↔ ticks através de três **globais do próprio jogo**
(na `.data` do exe, nunca escritas pelo jogo):

| RVA | Original | 60 FPS | Papel |
|---|---|---|---|
| `0x475C880` | `30.0f` | `60.0f` | FPS (≈140 usos no código do jogo) |
| `0x475C884` | `15.0f` | `30.0f` | FPS/2 |
| `0x475C888` | `1/30`  | `1/60`  | delta por tick (`game+0x240D4`) |

Além disso, **10 inicializadores estáticos do CRT** calculam, na partida do
processo, tabelas de contagem de frames a partir do FPS (`FPS*1.5`, `FPS*3`,
`FPS*5`, `FPS*10`, `FPS*12`, `FPS/2`…`FPS/10`, …).

A DLL escreve os três valores **dentro do `DllMain`**. Como `dwmapi.dll` é import
estático do exe, isso roda *antes* desses inicializadores — o jogo inteiro vê
60 FPS desde o início, como se tivesse sido compilado assim.

Depois, uma thread grava `FrameRateLimit=60` em
`%LOCALAPPDATA%\Kamiwaza\Saved\Config\WindowsNoEditor\GameUserSettings.ini`
(o local que o UE4 realmente usa) e confere no log que a tabela derivada
foi construída com 60 (`FPS*12 = 720`).

## Por que as versões anteriores tinham bugs

- **Item usado 2x / cutscenes em 2x**: os valores eram escritos ~1 s depois da
  partida (thread com `Sleep`), *depois* dos inicializadores estáticos. As
  tabelas derivadas ficavam com valores de 30 FPS enquanto o jogo rodava 60
  ticks/s, então tudo que dependia delas disparava com o dobro da velocidade.
- **`je→jmp` em `0xD9EEDF`** não era um "fix de cutscene": o bit `0x40` de
  `game+0x2410C` é uma flag de *item equipado*; o patch desligava o efeito
  desse item. Removido.
- **Floats em `0x47C1E30` / `0x47C25D8`**: dados internos do engine UE4, sem
  relação com o timing do jogo. Removidos.
- **Gate de 1500 ms em `0xE099E0`**: essa função é o `RemoveAtIndex` genérico
  de uma lista usada por vários containers; bloquear chamadas por tempo
  quebrava remoções legítimas. Removido, não é mais necessário.
- **Hook de Present "auto-curativo"**: nada no jogo reescreve esses globais.
  Removido, junto com MinHook e a criação de device D3D11.

## Build

```bash
cd dll && make        # mingw-w64 -> build/dwmapi.dll
```

## Instalação

1. Copie `build/dwmapi.dll` para `.../Kamiwaza/Binaries/Win64/` (ao lado do exe).
2. Wine/Proton: launch options `WINEDLLOVERRIDES="dwmapi=n,b" %command%`.

A DLL só altera algo se encontrar os valores originais (30 / 15 / 1/30);
em outro build do exe ela registra o erro e não toca em nada.

## Log

`%LOCALAPPDATA%\KamiwazaMod\dll.log`. Execução correta:

```
Kamiwaza 60fps: game FPS globals set to 60 before CRT init
Fps_SetIni: FrameRateLimit=60 -> ...\Kamiwaza\Saved\Config\WindowsNoEditor\GameUserSettings.ini
Fps_VerifyDerived: frame-count tables built at 60 FPS (FPS*12 = 720)
```

## Rollback

Remova `dwmapi.dll`. Opcionalmente volte `FrameRateLimit` para `30.000000`.

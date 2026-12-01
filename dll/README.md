# Kamiwaza 60 FPS — DLL Hook (em vez de patch de binário)

Versão em DLL do patch de 60 FPS para *Kamiwaza: Way of the Thief*
(UE4.27.1, `Kamiwaza.exe`). Em vez de modificar o `Kamiwaza.exe` no disco
(como faz o `patch_kamiwaza_60fps.py` do repo `kamiwaza60fps`), esta DLL é
colocada ao lado do executável e aplica **as mesmas alterações em runtime**,
na memória do processo — o arquivo do jogo permanece **virgem**.

## O que a DLL faz

Ao ser carregada pelo jogo (como `dwmapi.dll`), ela:

1. **`GameUserSettings.ini`** — grava `FrameRateLimit=60.000000`
   (o passo manual que o README do patch de binário exige).
2. **Framerate cap (5 floats)** — substitui as constantes de timing de 30 FPS
   pelos equivalentes de 60 FPS:

   | RVA | Antes | Depois |
   |---|---|---|
   | `0x475C880` | `30.0f` | `60.0f` (target FPS) |
   | `0x475C884` | `15.0f` | `30.0f` (half-rate) |
   | `0x475C888` | `1/30` | `1/60` (delta primary) |
   | `0x47C1E30` | `1/30` | `1/60` (delta secondary) |
   | `0x47C25D8` | `1/30` | `1/60` (fixed sim delta) |

3. **Cutscene desync fix (1 byte)** — muda `je` (`0x74`) para `jmp` (`0xEB`)
   no RVA `0xD9EEDF`, forçando o caminho de variable-delta na avaliação de
   sequências (corre o áudio na frente da animação em 60 FPS).
4. **Present hook auto-curativo** — hooka `IDXGISwapChain::Present` e, a cada
   frame, re-verifica os 5 floats. Se algum foi sobrescrito por algum
   subsystem do UE4, re-escreve. O estado "60 FPS" vira um *invariant* mantido
   pelo hook, não um *write once*.
5. **Item hook** — suprime a 2ª chamada de "remover item" em 1.5 s (corrige o
   bug de usar item duas vezes por um botão; workaround validado pelo
   `kamiwazaMod`).

Os 4 exports DWM que o jogo usa (`DwmFlush`, `DwmIsCompositionEnabled`,
`DwmSetWindowAttribute`, `DwmGetCompositionTimingInfo`) são **forwarded** para
o `dwmapi.dll` real do sistema, então os calls DWM do jogo funcionam
transparentemente.

## Por que DLL (e não patch de binário)

| Aspecto | Patch de binário (Python) | Esta DLL |
|---|---|---|
| `Kamiwaza.exe` no disco | Modificado (novo arquivo) | **Virgem** (hash == original) |
| Steam "Verify integrity" | Pode invalidar hash / forçar re-download | Nunca reclama (arquivo intacto) |
| Rollback | Restaurar exe original | Remover a DLL |
| Robustez a sobrescrita | Não (write once) | Sim (hook auto-curativo) |
| Requer launcher/injetor? | Não | Não (shadow DLL carrega sozinha) |

## Build

Requer **mingw-w64** (cross-compiler para Windows a partir do Linux) ou
MSVC/MinGW nativo no Windows.

```bash
# Neste Linux (mingw-w64 já instalado via pacman)
cd dll
make
# Produz build/dwmapi.dll
```

No Windows (MSVC):
```bat
cl /LD /O2 src\dllmain.cpp src\dummy\dummy.cpp src\memory\memory.cpp ^
   src\hook\hook.cpp src\fps\fps.cpp src\log\log.cpp ^
   /Fe:build\dwmapi.dll dwmapi.def ^
   src\minhook\minhook.a -ld3d11 -ldxgi
```

## Instalação

1. Copie `build/dwmapi.dll` para:
   ```
   steamapps/common/Kamiwaza Way of the Thief/Kamiwaza/Binaries/Win64/
   ```
   (ao lado do `Kamiwaza.exe`).

2. **Não** edite nenhum arquivo. A DLL cuida do `GameUserSettings.ini` sozinha.

3. No **Wine/Proton** (Linux), adicione ao launch options:
   ```
   WINEDLLOVERRIDES="dwmapi=n,b"
   ```

## Teste (critérios)

1. **FPS**: `stat unit` (console do jogo, `~`) deve mostrar ~60, não 30.
   Alternativa: PresentMon / RivaTuner Statistics Server.
2. **Tempo in-game**: o relógio avança ~10 s em 10 s reais (não 5, não 20).
3. **Cutscenes**: cenas que antes dessincronizaram — boca/corpo alinhados com a voz.
4. **Item**: usar item → exatamente 1 consumo por botão.
5. **Save/load**: salvar, sair, recarregar → ainda 60 FPS.
6. **Integridade**: `SHA-256` do `Kamiwaza.exe` no disco == SHA-256 original
   (prova de que nada foi modificado em arquivo).

## Log

A DLL grava log em:
```
%LocalAppData%\KamiwazaMod\dll.log
```
(no Windows) ou
```
~/.local/share/...  (via Wine, mapeado para o prefixo)
```

Linhas relevantes:
- `Fps_ApplyAll: applied 5 floats + je->jmp byte` → patch inicial OK.
- `PresentHook: self-healing Present hook active` → hook auto-curativo ativo.
- `ItemHook: item double-use gate active` → gate de item ativo.
- `Fps_Heal: re-applied N overwritten value(s)` → algo sobrescreveu e o hook corrigiu.

## Rollback

1. Remova a `dwmapi.dll` da pasta do jogo.
2. (Opcional) Restaure `FrameRateLimit` no `GameUserSettings.ini` para `30.000000`.
3. O `Kamiwaza.exe` nunca foi modificado, então não há nada a restaurar nele.

## Estrutura

```
dll/
├── dwmapi.def              # exports/forwarders (38 funções dwmapi)
├── Makefile                # mingw cross-compile
├── README.md               # este arquivo
└── src/
    ├── dllmain.cpp         # DllMain (mínimo) + WorkerThread
    ├── dummy/
    │   ├── dummy.cpp      # descobre endereço Present via vtable D3D11
    │   └── dummy.h
    ├── fps/
    │   ├── fps.cpp        # Fps_ApplyAll / Fps_Heal / Fps_SetIni
    │   └── fps.h
    ├── hook/
    │   ├── hook.cpp       # Present hook (auto-curativo) + Item hook
    │   └── hook.h
    ├── log/
    │   ├── log.cpp        # logger thread-safe (arquivo + OutputDebugString)
    │   └── log.h
    ├── memory/
    │   ├── memory.cpp     # WriteFloat/WriteByte/ReadFloat/ReadByte
    │   └── memory.h       # RVAs + valores esperados
    └── minhook/
        ├── MinHook.h      # API pública (copiada do kamiwazaMod)
        └── minhook.a      # lib estática COFF x86-64 (copiada do kamiwazaMod)
```

## Origem / créditos

- RVAs e análise: `giovanni-marchisio/kamiwaza60fps` (Ghidra 11.3.2 + Capstone).
- Estrutura DLL + MinHook + hooks: `giovanni-marchisio/kamiwazaMod` (base provada).
- Este projeto: versão limpa e auto-curativa, construída a partir dos dois.

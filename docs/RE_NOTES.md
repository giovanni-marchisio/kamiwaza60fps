# Notas de Engenharia Reversa — Kamiwaza: Way of the Thief

Investigação sobre constantes de framerate, velocidade de animação e timing no
`Kamiwaza.exe` (UE4.27.1, PE x64, 81,519,616 bytes).

> **Correções (análise posterior — ver `dll/README.md`):**
> - **§4 está errado:** os valores de 60 FPS "em memória" vinham de um
>   `dwmapi.dll` (kamiwazaMod) já presente na pasta do jogo. O exe sozinho
>   roda com 30 / 15 / 1/30.
> - **§5:** o bit `0x40` de `game+0x2410C` é uma flag de *item equipado*
>   (montada em `FUN_140d651d0` a partir dos itens equipados), não
>   fixed/variable delta. O `je→jmp` desligava o efeito desse item.
> - **§1, #4 e #5** (`0x47C1E30`, `0x47C25D8`) são dados do engine UE4, sem
>   relação com o timing do jogo.
> - **§6:** o UE4 lê o `GameUserSettings.ini` em
>   `%LOCALAPPDATA%\Kamiwaza\Saved\Config\WindowsNoEditor\`, não em
>   `<jogo>/Saved/`.
> - **§9b:** `0xE099E0` é um `RemoveAtIndex` genérico de lista. A causa raiz
>   da velocidade 2× (cutscenes, item) são 10 inicializadores estáticos do
>   CRT que derivam tabelas de frames do global de FPS antes do patch
>   tardio. A DLL agora escreve os globais no `DllMain`.

---

## 1. Os 6 pontos de patch (conhecidos)

O `patch_kamiwaza_60fps.py` (repo `giovanni-marchisio/kamiwaza60fps`) modifica
6 localizações. Todas em seções de dados (não em código):

| # | RVA | Seção | Antes (30 FPS) | Depois (60 FPS) | Papel |
|---|---|---|---|---|---|
| 1 | `0x475C880` | `.data` | `30.0f` (`0x41F00000`) | `60.0f` (`0x42700000`) | Target FPS |
| 2 | `0x475C884` | `.data` | `15.0f` (`0x41700000`) | `30.0f` (`0x41F00000`) | Half-rate companion |
| 3 | `0x475C888` | `.data` | `1/30` (`0x3D088889`) | `1/60` (`0x3C888889`) | Delta primary |
| 4 | `0x47C1E30` | `.data` | `1/30` (`0x3D088889`) | `1/60` (`0x3C888889`) | Delta secondary |
| 5 | `0x47C25D8` | `.data` | `1/30` (`0x3D088889`) | `1/60` (`0x3C888889`) | Fixed sim delta |
| 6 | `0xD9EEDF` | `.textwritable` | `je` (`0x74`) | `jmp` (`0xEB`) | Cutscene desync fix |

### Contexto da tabela de 3 floats (RVA `0x475C880`–`0x475C888`)

Os 3 floats `[30.0f, 15.0f, 1/30]` são **isolados** — não fazem parte de uma
tabela grande de dados. O vizinho imediatamente antes são valores ~303.9 (dados
diferentes) e o vizinho imediatamente depois é `1, 64.0f, 255.0f, 20.0f, 48.0f`.
Isso confirma que são constantes de timing, não dados de geometria.

### Como os valores são consumidos

Os 5 floats são carregados via `movss xmm0, [rip+disp]` (endereço relativo a
RIP). **Não há fronteira natural de função** — são dados brutos lidos em vários
pontos do código. Por isso a abordagem de **write em runtime** (da DLL) é a
correta; um hook de função tradicional não se aplica a dados.

---

## 2. Relação entre os arquivos `.exe`

### 2.1 Os 8 exes encontrados

Todos têm o mesmo tamanho (81,519,616 bytes). Há exes em 3 locais:
- `Kamiwaza/Binaries/Win64/` (main)
- `Kamiwaza/Binaries/Win64/backup/`
- `Kamiwaza/Binaries/Win64/backup/junk/`

| # | Arquivo | Data | target_fps | half_rate | deltas | je_opcode | SHA-256 (16) |
|---|---|---|---|---|---|---|---|
| 1 | `junk/Kamiwaza.exe.bak` | mar 2026 | **30** | **15** | **1/30** | **`je`** | 0d5995f374725178 |
| 2 | `junk/Kamiwaza_b.exe` | set 9 | 60 | 30 | 1/60 | `jmp` | e7f4ae36c5ad113b |
| 3 | `junk/Kamiwaza_v2.exe` | set 9 | 60 | 30 | 1/60 | `je` | 0a134e5d21375a9e |
| 4 | `junk/Kamiwaza_bak.exe` | set 21 | 60 | 30 | 1/60 | `jmp` | b1247bf3cce82234 |
| 5 | `backup/KamiwazaV1.exe` | set 9 | 60 | 30 | 1/60 (parcial) | `je` | a0a8a86b125f0ded |
| 6 | `backup/Kamiwaza.exe` | set 9 | 60 | 30 | 1/60 | `je` | 0a134e5d21375a9e |
| 7 | `backup/Kamiwaza_60fps.exe` | set 21 | 60 | 30 | 1/60 | `jmp` | b1247bf3cce82234 |
| 8 | `main/Kamiwaza.exe` | set 21 | **30** | **15** | **1/30** | **`je`** | **fc9656bc9a8884aa** |

### 2.2 Identidades (mesmo SHA-256)

- **`junk/Kamiwaza_v2.exe`** = **`backup/Kamiwaza.exe`** (SHA-256 `0a134e5d...`)
- **`junk/Kamiwaza_bak.exe`** = **`backup/Kamiwaza_60fps.exe`** (SHA-256 `b1247bf3...`)

### 2.3 O binário ORIGINAL

**`junk/Kamiwaza.exe.bak` (março 2026)** é o **binário original** (não patcheado, 30 FPS):
- Valores "antes" nos 5 floats (30.0f, 15.0f, 1/30×3)
- Byte `je` (`0x74`) no RVA `0xD9EEDF`
- É o arquivo que o `patch_kamiwaza_60fps.py` foi feito pra modificar

**`main/Kamiwaza.exe`** também tem os valores de 30 FPS no disco — e o SHA-256 `fc9656bc...` é o mesmo que o `kamiwaza60fps` lista como baseline verificado.

### 2.4 Evolução aparente do patch

1. **`KamiwazaV1.exe`** (tentativa 1): patchear só os 3 floats "principais" — incompleto.
2. **`backup/Kamiwaza.exe`** / **`junk/Kamiwaza_v2.exe`** (tentativa 2): os 5 floats, mas `je` NÃO patcheado.
3. **`Kamiwaza_60fps.exe`** / **`junk/Kamiwaza_bak.exe`** (versão final): os 5 floats + `je→jmp` = patch completo.

### 2.5 `Kamiwaza.exe.bak` (março 2026) vs `main/Kamiwaza.exe`

Diferem em **3 bytes** (offsets `0x030a065e`, `0x03a70286`, `0x03e67a76`): `.bak` tem `4e`, `main` tem `3e`. São os mesmos 3 offsets que aparecem nas comparações de backup — provavelmente algum checksum/versão.

---

## 3. Strings de framerate no binário

A string literal `30fps` aparece em `.rdata` (file offset `0x3E35A80`, RVA
`0x3E36880`). O contexto imediato:

```
... 30fps \x00\x00\x00 24000fps \x00\x00\x00 ... LevelSequence ...
```

Ou seja: `30fps` e `24000fps` são **partes de uma tabela de metadados de
framerate** do engine UE4 (provavelmente para Level Sequences/cinematics). Isso
**NÃO é** uma constante de timing do jogo — é metadado do engine, presente em
qualquer jogo UE4. Não precisa de patch.

Outras strings relacionadas a framerate que aparecem (todas do engine UE4):
- `FrameRate`, `DefaultFrameRate`, `CustomFrameRate`
- `GetFPS`, `GetFrameRate`, `SetFrameRate`
- `MaxDeltaTimePerTick`, `MaxDeltaTime`
- `PlaybackRate`, `bPlaybackRateEnabled`
- `TimeDilation`, `CustomTimeDilation`
- `FixedFrameRateCustomTimeStep.h`

---

## 4. Descoberta crítica: o jogo escreve 60 FPS em runtime

**Encontrado durante a validação runtime (Wine 11.22 + `yama=0`):**

Mesmo a instância **fresca** do `Kamiwaza.exe` (main), carregada do arquivo que
tem valores de **30 FPS no disco**, já tem valores de **60 FPS em memória** logo
após o load:

| Localização | Arquivo no disco | Memória do jogo vivo (fresco) |
|---|---|---|
| `target_fps` | `00 00 F0 41` (30.0f) | `00 00 70 42` (**60.0f**) |
| `half_rate` | `00 00 70 41` (15.0f) | `00 00 F0 41` (**30.0f**) |
| `delta_primary` | `89 88 08 3D` (1/30) | `89 88 88 3C` (**1/60**) |
| `delta_secondary` | `89 88 08 3D` (1/30) | `89 88 88 3C` (**1/60**) |
| `fixed_sim_delta` | `89 88 08 3D` (1/30) | `89 88 88 3C` (**1/60**) |
| `je_opcode` | `74` (je) | `EB` (**jmp**) |

### Implicação

O `Kamiwaza.exe` que temos aqui **já é um build modificado que roda a 60 FPS** —
ele escreve os valores de 60 FPS nesses endereços em runtime, ao iniciar, mesmo
com o arquivo tendo valores de 30 FPS no disco.

**Consequência para o projeto:** a DLL construída (ver `dll/`) é tecnicamente
correta mas **redundante** para este arquivo específico, porque o jogo já roda a
60 FPS. O hook auto-curativo no `Present` seria um no-op (os valores já estão
corretos em memória).

### Quando a DLL seria necessária

- Se o objetivo for aplicar o patch a um `Kamiwaza.exe` **original** (não
  modificado, que roda a 30 FPS) — a DLL é a solução correta.
- Se o objetivo for ter um mecanismo de "garantir 60 FPS" que sobreviva a
  updates do jogo (o hook auto-curativo é a robustez).

---

## 5. O byte `je` (RVA `0xD9EEDF`) — desmontado

O byte `je` está em uma instrução `je rel8` que testa um **bit de "fixed delta"**. A desmontação ao redor (VA = `0x140000000` + RVA):

```asm
140d9eed8:  testb   $0x40, 0x2410c(%rcx)    ; testa bit 0x40 (bit 6) em [rcx+0x2410c]
140d9eedf:  je      0x140d9eef8             ; <-- O BYTE PATCHEADO (0x74 = je)
                                             ;   se bit NAO setado, pula para o caminho variable-delta
140d9eee1:  call    0x140de9010             ; se bit setado, executa este caminho (fixed-delta)
140d9eee6:  mov     $0x4d, %ecx
140d9eeeb:  call    0x140de8e70
140d9eef0:  mulss   %xmm0, %xmm6
140d9eef4:  mulss   %xmm0, %xmm7
140d9eef8:  call    0x140de9100             ; ponto de reuniao dos dois caminhos
```

### O que significa

- O bit `0x40` em `[rcx+0x2410c]` é a **bandeira de "fixed delta"**:
  - **Setado (1)**: o jogo usa delta de tempo **fixo** (caminho `call 0x140de9010`).
  - **Não setado (0)**: o jogo usa delta de tempo **variável** (pula para `0x140d9eef8`).
- O patch `je→jmp` **força** o salto incondicional — ou seja, **sempre** toma o caminho variable-delta, independentemente do bit. Isso mantém áudio/animação sincronizados em 60 FPS (o "cutscene desync fix").

### Responde uma das duas questões em aberto do plano

O plano tinha duas questões em aberto que exigiam acesso à memória em runtime:
- (a) algo sobrescreve os 5 floats após o load? → **SIM** — o jogo escreve os valores de 60 FPS em runtime (ver §4).
- (b) quem possui o bit `0x40` em `[rcx+0x2410c]` (fixed-delta flag)? → **É uma bandeira de fixed-vs-variable delta** (ver esta seção). O patch `je→jmp` força o variable-delta.

### Referência cruzada ao float `target_fps`

O mesmo bloco de código também carrega o float `target_fps` (RVA `0x475C880`):

```asm
140d9ef3e:  movss   0x39bd93a(%rip), %xmm1    # 0x14475c880  <-- target_fps
```

Isso confirma que o `target_fps` é consumido neste ponto do código (via `movss` com endereço relativo a RIP).

---

## 6. `GameUserSettings.ini` — fator de controle adicional

**Informação fornecida pelo usuário:** modificar o `GameUserSettings.ini`
(reverter `FrameRateLimit` para `30`) **também** faz o jogo voltar ao normal
(30 FPS).

### O que significa

O framerate do jogo é controlado por **dois** fatores:
1. Os 5 floats + 1 byte no `Kamiwaza.exe` (o "60fps patch")
2. `FrameRateLimit` no `GameUserSettings.ini`

Se **qualquer um** deles estiver em 30, o jogo roda a 30 FPS. Os dois precisam
estar em 60 para o jogo rodar a 60 FPS.

### Local do arquivo

`GameUserSettings.ini` fica em:
```
<Kamiwaza>/Saved/Config/WindowsNoEditor/GameUserSettings.ini
```

**Atenção:** esse arquivo **NÃO existe** no dump fornecido — é criado quando o
jogo roda pela primeira vez. Por isso não dá pra checar o estado "antes"
(30 FPS) sem rodar o jogo.

### Implicação para o teste da DLL

Para testar a DLL completamente, precisamos de:
- O exe **original** (30 FPS) = `junk/Kamiwaza.exe.bak` (março 2026) ✓
- O `GameUserSettings.ini` com `FrameRateLimit=30` (o "normal") — criado ao
  rodar o jogo pela primeira vez.

---

## 7. Constantes de velocidade de animação

Não encontrei constantes de velocidade de animação **isoladas** além dos 5
floats conhecidos. O "speed" das animações em UE4 é tipicamente derivado do
delta time (1/30 ou 1/60), que é um dos 5 floats. Ou seja, patchear o delta
time já afeta a velocidade das animações indiretamente.

Se houver um `PlaybackRate` ou `TimeDilation` específico do jogo (não do
engine), ele estaria em `.data` como um float isolado. Não encontrei nada além
dos 5 conhecidos.

---

## 8. Metodologia

- **Ferramentas:** Python 3 + `pefile` + `struct`, `xxd`, `strings`, `objdump`
  (mingw-w64), Wine 11.22 para rodar o jogo.
- **Acesso à memória do jogo:** `/proc/<pid>/mem` com `process_vm_readv` (após
  `yama ptrace_scope=0` via sudo).
- **Limitação:** o `Kamiwaza.exe` original (não modificado) **NÃO está
  disponível** neste dump — só a versão modificada (que já roda a 60 FPS).
  Por isso não dá pra testar o "antes" (30 FPS) sem o binário original.

---

## 9. Teste final da DLL — resultado

### Setup do teste

- **Exe original** (30 FPS no disco): `game/Kamiwaza/Binaries/Win64/backup/junk/Kamiwaza.exe.bak` (março 2026)
- **DLL**: a que compilei (`dll/build/dwmapi.dll`)
- **Wine prefix**: `wineprefix-test` (novo)
- **Diretório de teste**: `test-Kamiwaza/` (cópia do jogo, com exe original + minha DLL)

### Resultado: ✅ A DLL FUNCIONA COMPLETAMENTE

| Verificação | Resultado |
|---|---|
| DLL carregada pelo jogo | ✅ |
| Log limpo e legível | ✅ (6 mensagens com timestamp + nível) |
| `GameUserSettings.ini` criado no local correto | ✅ (`test-Kamiwaza/Saved/Config/WindowsNoEditor/`) |
| `FrameRateLimit=60.000000` no `.ini` | ✅ |
| `target_fps` em memória = 60.0f | ✅ (era 30.0f no disco) |
| `half_rate` em memória = 30.0f | ✅ (era 15.0f no disco) |
| `delta_primary/secondary/fixed_sim` em memória = 1/60 | ✅ (era 1/30 no disco) |
| `je_opcode` em memória = `jmp` (0xEB) | ✅ (era `je` no disco) |
| Self-healing Present hook ativo | ✅ |
| Item double-use gate ativo | ✅ |
| **`Kamiwaza.exe` no disco permanece virgem** | ✅ (SHA-256 idêntico ao original) |

### Log da DLL (saída real)

```
[13:31:34] [INFO] Kamiwaza 60fps DLL: worker thread started
[13:31:35] [INFO] Fps_SetIni: GameUserSettings.ini FrameRateLimit=60
[13:31:35] [INFO] Fps_ApplyAll: applied 5 floats + je->jmp byte
[13:31:35] [INFO] PresentHook: self-healing Present hook active
[13:31:35] [INFO] ItemHook: item double-use gate active
[13:31:35] [INFO] Kamiwaza 60fps DLL: all patches + hooks applied
```

### Conclusão

A DLL levanta o jogo de **30 FPS → 60 FPS em runtime**, sem modificar o binário no disco. É exatamente o objetivo do projeto. Os dois bugs (log corrompido + local errado do `.ini`) foram corrigidos.

## 9b. Fase 3 — Bug de "usar item duas vezes" (análise estática)

O bug: pressionar o botão de usar item **uma** vez consome **dois** itens.
O `kamiwazaMod` corrige com um workaround de timer (suprime a 2ª chamada em
1500 ms). A Fase 3 quer encontrar a causa raiz e substituir o timer.

### O que `FUN_140e099e0` (RVA `0xE099E0`) realmente é

**RemoveAtIndex(container, index)** — remove o nó na posição `index` de uma
lista duplamente encadeada de ponteiros de item.

- Layout do nó: `{Prev@+0x00, Next@+0x08, item_ptr@+0x10}`.
- Layout do container: `{sentinel@+0x10, head@+0x18, count@+0x20}`.
- Retorna o `item_ptr` removido em `rax`.

### O grupo de 4 funções (interface do container)

O endereço de `FUN_140e099e0` está armazenado em `.rdata` (5 locais). Cada local
faz parte de um grupo de 4 funções adjacentes:

| # | RVA | Função |
|---|---|---|
| `[0]` | `0xE0A080` | **InsertAtIndex(container, index, item)** |
| `[1]` | `0xE09840` | **RemoveByValue(container, value)** — procura `item->0x94 == value` |
| `[2]` | `0xE099E0` | **RemoveAtIndex(container, index)** ← alvo do hook |
| `[3]` | `0xE0AC80` | **RemoveByValueWithCallback** — chama `item->vtable[1](1)` antes de unlink |

### Dispatch indireto (por que não há `call` direto)

- **0 sites de `call rel32`** apontando para `0x140e099e0`.
- O endereço aparece como **valor** em `.rdata`, e a região mostra um
  **interface estilo-vtable de 7 funções** repetido ~6 vezes (várias classes
  implementam o mesmo container). Ou seja: o caller carrega um ponteiro de
  função e chama indiretamente (`call [rax+off]`).

### Consequência para o diagnóstico

Como o dispatch é indireto, o caller estático não é trivial de rastrear. O
caminho confiável (o que o plano especifica) é **empírico**: instrumentar o
hook para registrar `(container, index, callerRVA, timestamp)` + return value
de cada chamada, capturar as duas chamadas que disparam num único aperto de
botão, e comparar. O `callerRVA` (endereço logo após o `call` do caller)
identifica o responsável.

### Artefatos da Fase 3

- `dll/src/hook/hook.cpp` — hook de item instrumentado (registra entradas + saídas).
- `dll/Makefile` — novo alvo `make diag` → `build/dwmapi.diag.dll`.
- `PHASE3_RUNBOOK.md` — passo a passo para capturar as duas chamadas no Wine.

### Causa raiz (hipótese, a confirmar com o capture)

Provavelmente o mesmo modelo de fixed-delta duplicado do path de input: em
60 FPS o motor processa o evento de "usar item" duas vezes (o aperto dispara o
remove duas vezes), e como a primeira remoção desloca a lista, a segunda
remoção no mesmo índice consome o item errado. O `callerRVA` + `index` do
capture confirmam isto.

## 10. Referências

- `giovanni-marchisio/kamiwaza60fps` — patcher Python (on-disk) + análise Ghidra
- `giovanni-marchisio/kamiwaza60fps` → `CUTSCENE_DESYNC.md` (recuperado do dump)
- `giovanni-marchisio/kamiwazaMod` — versão DLL (base deste projeto)
- `Vmarcelo49/pika` — scanner de memória não-parante (Wine/Proton)
- Este projeto — versão limpa e auto-curativa, construída a partir dos dois

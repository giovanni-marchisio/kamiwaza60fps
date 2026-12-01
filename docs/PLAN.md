# Plano: Kamiwaza 60 FPS — de patch de binário para DLL de hook

> Alvo: `Kamiwaza.exe` (Kamiwaza: Way of the Thief, UE4.27.1, PE x64, base de imagem `0x140000000`)
> Repos: `giovanni-marchisio/kamiwaza60fps` (Python, patch on-disk) · `giovanni-marchisio/kamiwazaMod` (C/C++, DLL)

---

## ⚠️ Descoberta crítica (validação runtime)

**O `Kamiwaza.exe` fornecido JÁ é um build modificado que roda a 60 FPS.**

Validação feita neste PC Linux (Wine 11.22 + `yama ptrace_scope=0`):

1. **Arquivo no disco** (`game/Kamiwaza/Binaries/Win64/Kamiwaza.exe`): os 5 floats + byte do `je` estão nos valores **originais de 30 FPS** (30.0f, 15.0f, 1/30×3, `je`=0x74). Confirmado via `xxd` nos offsets de arquivo.
2. **Jogo vivo em memória** (PID fresco, logo após o load): os 5 floats + byte estão nos valores **de 60 FPS** (60.0f, 30.0f, 1/60×3, `jmp`=0xEB). Confirmado via leitura de `/proc/<pid>/mem`.

**Conclusão:** o build do jogo escreve os valores de 60 FPS nesses endereços **em runtime**, ao iniciar — mesmo com o arquivo tendo valores de 30 FPS no disco. Ou seja:
- O "patch de 60 FPS" (mudar as constantes do arquivo de 30 FPS para 60 FPS) **não é necessário para este build** — o jogo já roda a 60 FPS.
- A DLL do projeto é, portanto, **redundante** para este arquivo específico (o hook auto-curativo no Present seria um no-op, pois os valores já estão corretos em memória).

**Implicação para o projeto:** a DLL construída (ver `/home/marcelo/Agent/kamiwaza-dll-plan/dll/`) é tecnicamente correta e funcional, **mas não é necessária** para o `Kamiwaza.exe` fornecido, porque ele já roda a 60 FPS. A DLL seria útil se:
- O objetivo for aplicar o patch a um `Kamiwaza.exe` **original** (não modificado, que roda a 30 FPS), ou
- O objetivo for ter um mecanismo de "garantir 60 FPS" que sobreviva a updates do jogo (o hook auto-curativo).

---

## 0. Descoberta-chave: o `kamiwazaMod` JÁ é a versão DLL

O repo `kamiwazaMod` compila um `dwmapi.dll` (shadow do DLL do sistema) que, colocado em
`Kamiwaza/Binaries/Win64/`, aplica **as mesmas 6 alterações do patch de binário em runtime**,
sem tocar no arquivo:

| O que faz | Onde |
|---|---|
| Escreve `FrameRateLimit=60.000000` no `GameUserSettings.ini` (o passo manual exigido pelo README do patch de binário) | `src/dll/dllmain.cpp::WriteToIni()` |
| Aplica os 5 floats via `VirtualProtect` + write em memória | `src/dll/dllmain.cpp::PatchFPS()` + `src/memory/memory.cpp` |
| Aplica a mudança `je`→`jmp` (byte `0xEB`) no RVA `0xD9EEDF` | `WriteByte(FIXED_FRAME_BRANCH, 0xEB)` |
| MinHook: `IDXGISwapChain::Present` (vtable) + função de item no RVA `0xE099E0` (workaround do double-use) | `src/hook/hook.cpp` |
| Exporta/forwards todos os símbolos de `dwmapi` para o DLL real (`.def` com forwarders) | `dwmapi.def` |

**Consequência:** a migração "binário → DLL" está ~80% feita. O trabalho real é:

1. **validar** que o approach shadow-DLL funciona de forma confiável (e no Wine);
2. **decidir** quão "hook-pure" queremos ser (escrever dados vs. hookar funções);
3. **completar** o que está faltando (lookup por assinatura, verificação, diagnóstico real do bug de item);
4. **testar** contra os critérios do final.

### Tabela de equivalência (patch on-disk → write em runtime)

| # | File offset (exe) | VA | RVA (base 0x140000000) | Antes | Depois | Tipo |
|---|---|---|---|---|---|---|
| 1 | `0x0475B080` | `0x14475C880` | `0x475C880` | `30.0f` | `60.0f` | dados |
| 2 | `0x0475B084` | `0x14475C884` | `0x475C884` | `15.0f` | `30.0f` | dados |
| 3 | `0x0475B088` | `0x14475C888` | `0x475C888` | `1/30` | `1/60` | dados |
| 4 | `0x047C0630` | `0x1447C1E30` | `0x47C1E30` | `1/30` | `1/60` | dados |
| 5 | `0x047C0DD8` | `0x1447C25D8` | `0x47C25D8` | `1/30` | `1/60` | dados |
| 6 | `0x0D9E4DF` | `0x140D9EEDF` | `0xD9EEDF` | `je` (`0x74`) | `jmp` (`0xEB`) | código (1 byte) |

Os RVAs 1–6 batem exatamente com `src/memory/memory.h` (`TARGET_FPS`, `FPS_HALF_RATE`,
`FRAME_DELTA`, `FRAME_DELTA_2`, `FRAME_DELTA_3`, `FIXED_FRAME_BRANCH`). ✓

### Fatos verificados contra o binário real (não só contra o README)

O `Kamiwaza.exe` foi baixado do dump fornecido e inspecionado com `pefile` + `objdump`.
Todos os itens abaixo foram **confirmados em dados reais**, não apenas lidos na documentação:

| Verificação | Resultado | Evidência |
|---|---|---|
| Tamanho do arquivo | `81,519,616` bytes (bater com o README) | `stat` |
| SHA-1 | `e1c8c04dc18aa720c97100c24d54146c64d4fb55` | hashlib |
| SHA-256 | `fc9656bc9a8884aa744f3cd92e0e2e6539123331b3f2e61daa2ccaa3e8ea56fc` | hashlib |
| RVA `0x475C880` | `.data`, **PRE-PATCH** = `0000f041` (30.0f) ✓ | pefile |
| RVA `0x475C884` | `.data`, **PRE-PATCH** = `00007041` (15.0f) ✓ | pefile |
| RVA `0x475C888` | `.data`, **PRE-PATCH** = `8988083d` (1/30) ✓ | pefile |
| RVA `0x47C1E30` | `.data`, **PRE-PATCH** = `8988083d` (1/30) ✓ | pefile |
| RVA `0x47C25D8` | `.data`, **PRE-PATCH** = `8988083d` (1/30) ✓ | pefile |
| RVA `0xD9EEDF` | `.text`, **PRE-PATCH** = `74` (`je`) ✓ | pefile |
| Importa `dwmapi.dll`? | **SIM** — 4 funções: `DwmFlush`, `DwmIsCompositionEnabled`, `DwmSetWindowAttribute`, `DwmGetCompositionTimingInfo` | pefile |
| Jogo inicia no Wine? | **SIM** — Wine 11.22, processo vivo compilando shaders D3D, ~700 MB RAM | processo |

**Implicações diretas:**

1. **A approach shadow-DLL é viável de ponta a ponta** — o jogo importa `dwmapi.dll`
   diretamente, então o `dwmapi.dll` que colocamos na pasta é carregado no lugar do do
   sistema. Não precisamos de injetor.
2. **Os 5 floats estão em `.data` (writable em runtime)** — escrever neles com
   `VirtualProtect` é seguro e não há risco de page read-only compartilhado.
3. **Nada do README precisa ser "corrigido"** — os offsets documentados batem com o arquivo.

**Ainda pendente (não resolvido — e o porquê):**
- Alguém sobrescreve os 5 floats após o load?
- Dono da bit `0x40` em `[rcx+0x2410c]` (flag fixed-delta)?

Tentativas feitas e o resultado de cada:

| Abordagem | Resultado |
|---|---|
| Ler `/proc/<pid>/mem` do jogo rodando no Wine | ❌ Bloqueado — o shell do agente não tem permissão de ptrace (`PermissionError: /proc/9177/mem`), restrição do kernel |
| Ghidra `analyzeHeadless` import+auto-análise em 1 passo | ❌ Análise roda até o fim, mas o checkpoint final falha: `Can't checkpoint with locked buffers (1 locks found)` — bug conhecido do Ghidra com binários grandes |
| Ghidra 2 passos (`-noanalysis` depois `-process`+script) | ❌ Stage 1 (import) OK; Stage 2 (`-process`) falha em `invalid filename specified` no parser de opções |

**Como resolver de forma confiável (no seu ambiente Windows):**
1. **Sobrescreve os floats?** → x64dbg ou Cheat Engine: abrir o `Kamiwaza.exe` original (não patcheado), deixar carregar até o menu, e colocar hardware-write breakpoint nos 5 endereços (`0x14475C880`, `...884`, `...888`, `0x1447C1E30`, `0x1447C25D8`). Se nenhum breakpoint disparar durante o uso normal, os writes da DLL são seguros e persistentes.
2. **Dono da flag fixed-delta?** → No x64dbg, breakpoint na instrução `test byte ptr [rcx+0x2410c], 0x40` (VA `0x140D9EED8`); quando disparar, `rcx` aponta para o objeto — anotar o valor e procurar referências para esse objeto. Alternativa: Ghidra **interativo** (não headless) abre o mesmo exe e faz o mesmo rastreio sem o bug de checkpoint.

**Por que o plano continua acionável sem essas respostas:**
A seção **1.5 (hook auto-curativo no Present)** torna a solução imune a ambas as perguntas. O hook re-verifica e re-escreve os 5 valores a cada frame, então:
- Se algo sobrescreve os floats → o hook corrige em ≤1 frame.
- Se o flag fixed-delta é o problema → a opção de zerar a flag (1.2) ou o byte patch (já existe) cobrem.
Ou seja: os dois itens pendentes **não bloqueiam a implementação**; só aumentam a confiança e permitem escolher a abordagem mais limpa.

---

## 1. Decisões de arquitetura

### 1.1 Os 5 floats não têm "hook" natural

Os floats são constantes de dados lidas diretamente com
`movss xmm0, [rip+disp32]` — não existe fronteira de função para interceptar. As opções:

- **(A) Write em runtime (o que `kamiwazaMod` faz)** — os valores já estão na memória do
  processo após o load do PE; escrever com `VirtualProtect` é simples e seguro. **Recomendado.**
- (B) Hookar a função-consumidora (o frame-timing gate no RVA `0xD9EDC0`) e reimplementar a
  lógica — sobrevive melhor a updates, mas exige reescrever a função e manter o hook atualizado.
  Só vale a pena se os writes em (A) mostrarem-se insuficientes.
- (C) Hookar `GetFrameRateForEnum` no RVA `0x143338E0` (o dispatcher identificado na análise
  do desync) para forçar valores 60fps — possível, mas muda semântica em todo o motor; arriscado.

**Decisão:** manter (A) para os floats. "Hook-pure" aqui é irrelevante — dados são dados.

### 1.2 A única mudança real de código é a byte #6 (`je`→`jmp`)

Três formas de eliminá-la sem patch de arquivo:

1. **In-memory byte patch (atual)** — 1 byte, `FlushInstructionCache`. Funciona, simples.
2. **Limpar a flag de fixed-delta em runtime** — o `test byte ptr [rcx+0x2410c], 0x40` lê uma
   bit-flag de um objeto. Se encontrarmos a instância desse objeto (o getter-thunk do struct
   `FFixedFrameRate{30,1}` mapeia para lá), zeramos o bit `0x40` e o motor nunca toma o
   caminho fixed-delta — **zero modificação de código, apenas dados**. Mais elegante; exige
   identificar o dono do objeto (fase 0).
3. **Hookar a função gate e ramificar no nosso código** — mesma lógica, via MinHook.

**Decisão:** começar com a opção 1 (já funciona); se a fase 0 achar o objeto facilmente,
migrar para a opção 2 (sem nenhum byte de código modificado em memória).

### 1.3 Estratégia de carga da DLL

| | **A) Shadow DLL (atual)** | **B) Injeção manual (launcher)** |
|---|---|---|
| Como | DLL com nome de um import do jogo (`dwmapi.dll`) na pasta do jogo; o loader do Windows a carrega no lugar do sistema | Launcher faz `CreateProcess` + `LoadLibrary` remoto ou manual mapping |
| Complexidade | Baixa | Média/alta |
| Dependência | O jogo precisa importar `dwmapi.dll` (verificar!) | Nenhuma |
| Wine | `WINEDLLOVERRIDES="dwmapi=n,b"` (já documentado) | Funciona, mas o launcher precisa rodar no Wine |
| Fragilidade | Se o jogo parar de importar `dwmapi` em update, deixa de carregar | Robusto |
| "Surpresa" | Shadowar um DLL do sistema pode mascarar bugs reais do DWM | Sem side effects |

**Decisão:** manter a **opção A** (shadow DLL) como caminho principal — é o que já existe e
já foi validado na prática pelo `kamiwazaMod`. Fase 0 confirma que `Kamiwaza.exe` (ou algum
seu import) realmente importa `dwmapi.dll`.

### 1.4 Timing de aplicação

`DllMain` roda com **loader lock** — não fazer nada pesado lá (o `kamiwazaMod` já faz certo:
só `CreateThread`). A thread deve:

- aguardar o processo estabilizar (poll com `GetModuleHandleA(NULL)` / sleep curto, ou melhor:
  aplicar os patches no primeiro `Present` hookado, que garante que o motor já criou o
  swapchain e já passou do init);
- fazer **readback** de cada valor escrito e logar sucesso/falha.

### 1.5 Robustez: hook "auto-curativo" no Present (recomendado)

A pergunta "alguém sobrescreve os 5 floats depois do load?" é difícil de responder 100%
sem instrumentation runtime. Em vez de depender da resposta, **tornamos a solução imune a ela**:

- O hook de `IDXGISwapChain::Present` (que o `kamiwazaMod` já cria, mas hoje é **no-op**)
  é usado como verificação periódica barata: a cada chamada, comparar os 5 valores em
  memória com os esperados (60.0f, 30.0f, 1/60, 1/60, 1/60). Se algum divergiu,
  reescrever.
- Custo: 5 comparações de 4 bytes por frame — desprezível.
- Benefício: mesmo que algum subsystem do UE4 (cvar reload, config re-apply, etc.)
  sobrescreva as constantes, a DLL as corrige dentro de um frame. O estado "60 FPS"
  vira um *invariant* mantido pelo hook, não um *write once*.

Isso transforma o `PresentHook` de "no-op inútil" em o componente central de robustez.
**Decisão:** implementar. Se o Ghidra headless confirmar que nada sobrescreve os valores,
o hook ainda é uma defesa em profundidade gratuita.

---

## 2. Fases de execução

### Fase 0 — Validação (sem escrever código novo)
1. **Imports** — ✅ **FEITO**: `Kamiwaza.exe` importa `dwmapi.dll` diretamente
   (`DwmFlush`, `DwmIsCompositionEnabled`, `DwmSetWindowAttribute`,
   `DwmGetCompositionTimingInfo`). A shadow DLL carrega sem injetor.
2. **Seções** — ✅ **FEITO**: as 5 constantes estão em `.data` (writable em runtime); o byte
   do `je` está em `.text`.
3. **Baseline runtime** — ⛔ **BLOQUEADO no ambiente do agente**: o jogo inicia no Wine, mas nem o shell (sem ptrace) nem o Ghidra headless (bug de checkpoint) conseguem responder "sobrescreve os floats?". Transferido para o seu ambiente Windows via x64dbg/Cheat Engine (instruções na seção de fatos verificados).
4. **Dono da flag fixed-delta** — ⛔ **BLOQUEADO** (idem). Transferido para o seu ambiente Windows.
5. **Hash do build** — ✅ **FEITO**: size `81,519,616`; SHA-1 `e1c8c04d…4fb55`;
   SHA-256 `fc9656bc…8ea56fc`.
6. **Gap no repo** — ✅ **FEITO**: `CUTSCENE_DESYNC.md` recuperado do dump do jogo
   (`Kamiwaza/Binaries/Win64/backup/junk/CUTSCENE_DESYNC.md`).

### Fase 1 — Skeleton da DLL (baseado no que existe)
- Manter `dwmapi.dll` + forwarders no `.def` (técnica atual).
- `DllMain`: mínimo (`CreateThread`), como já está.
- Thread de patch: esperar init → `WriteToIni()` → `PatchFPS()` → readback → log
  (ex.: `%LocalAppData%\KamiwazaMod\patch.log` ou output debug).
- Decidir se `PresentHook` continua (atualmente é **no-op** — só repassa para `oPresent`;
  ou usá-lo como gatilho de "já estabilizado" ou removê-lo).

### Fase 2 — Aplicar as 6 alterações
- 5 floats via `WriteFloat` (já existe).
- Byte #6 via `WriteByte(0xEB)` (já existe) **ou** zerar a flag do objeto (se a fase 0
  achar o dono) — nenhum byte de código modificado.
- Verificação por readback + exit code / log claro.

### Fase 3 — Bug de item: diagnóstico real em vez de timer
- O `ITEM_GATE_MS = 1500` do `kamiwazaMod` é um **workaround** (suprime a 2ª chamada em
  1.5 s), não uma correção. Com o hook de `FUN_140e099e0` já no lugar, logar stack/args
  das duas chamadas e achar por que o motor dispara o use duas vezes (provavelmente o
  mesmo fixed-delta duplicado no input path). Corrigir a causa e remover o gate.

### Fase 4 — Robustez e DX
- **Signature-based RVA lookup**: em vez de RVAs hardcoded, procurar os byte patterns
  (`00 00 F0 41` = 30.0f, `89 88 08 3D` = 1/30, e o pattern `74 ...` do `je`) para que a
  DLL sobreviva a updates do jogo sem recompilar.
- **Steam integrity**: sem alteração de arquivo → o "Verify integrity" do Steam nunca
  reclama (vantagem sobre o patch on-disk, que pode invalidar hash e forçar re-download).
- **Wine**: manter `WINEDLLOVERRIDES="dwmapi=n,b"` documentado.
- **Build**: cross-compile com mingw (`Makefile` já existe); adicionar `git tag` por build
  do jogo suportado.
- Opção futura: console command (`~` + `MaxFPS 60`) via hook de cvar como fallback.

### Fase 5 — Testes
1. **FPS**: `stat unit` (~60) + PresentMon (present rate ~60 Hz).
2. **Tempo**: relógio in-game avança ~10 s em 10 s reais.
3. **Cutscenes**: cenas que antes dessincronizaram — boca/corpo alinhados com voz.
4. **Item**: usar item → exatamente 1 consumo por botão.
5. **Save/load**: salvar, sair, recarregar → ainda 60fps, ini intacto.
6. **Sessão longa**: 30+ min sem drift de áudio/animação.
7. **Wine**: repetir o essencial (1–4) com o override.
8. **Integridade**: SHA-1 do `Kamiwaza.exe` no disco == SHA-1 original (prova de que nada
   foi modificado em arquivo).

---

## 3. Riscos e questões abertas

| Risco | Mitigação |
|---|---|
| `Kamiwaza.exe` não importa `dwmapi.dll` → shadow nunca carrega | Fase 0.1; plano B: escolher outro import ou injeção manual |
| Constantes em `.rdata` (read-only, page compartilhada) | `VirtualProtect` funciona; testar que o write persiste |
| Alguém sobrescreve os valores após nosso write (cvar system, reload de config) | Fase 0.3 (breakpoints); se necessário, reaplicar no `Present` hook |
| Update do jogo muda os offsets | Signature-based lookup (fase 4); tag por build |
| Shadow do DLL do sistema mascara comportamento real do DWM | Forwarders corretos no `.def` (já existem); testar em jogo limpo |
| `PresentHook` no-op hoje pode dar falsa sensação de cobertura | Fase 1: decidir gatilho vs. remover |
| Fixed-delta do *sim* (não só cutscene) ainda pode causar slow-mo se GPU não aguenta 60fps | Documentado no README do patch de binário; fora de escopo, mas monitorar |
| `CUTSCENE_DESYNC.md` ausente do repo | Fase 0.6 |

---

## 4. Critério de done (definição de pronto)

- `Kamiwaza.exe` **no disco é virgem** (hash == original da Steam).
- Jogo roda a ~60 FPS medidos (não apenas configurados), com tempo in-game em tempo real.
- Cutscenes em sync (sem áudio na frente da animação).
- Item consome uma vez por uso.
- Log da DLL confirma os 6 valores aplicados + readback OK.
- Funciona em Windows nativo e Wine (com o override documentado).
- README atualizado: instalação = copiar 1 DLL, sem passo de editar arquivo.

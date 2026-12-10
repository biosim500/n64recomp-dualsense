# Guia: recursos do DualSense em recompilações de N64 (N64Recomp)

Lições do mod do Star Fox 64: Recompiled, para reaproveitar em outros recomps (Zelda MM, Banjo, Mario Kart 64, DK64 etc.).

## 1. Arquitetura

```
jogo (MIPS recompilado) ──RECOMP_HOOK──> mod.c (específico do jogo)
                                           │ RECOMP_IMPORT(".", ...)
                                           ▼
                           n64recomp_dualsense.dll (genérica)
                                           │ GetProcAddress
                                           ▼
                           SDL2.dll do próprio recomp ──> DualSense
```

- **`native/`**: a DLL genérica. Não sabe nada sobre o jogo. Só oferece gatilhos, lightbar e vibração.
- **`mod/src/mod.c`**: tudo o que é específico do jogo. Lê o estado do jogo, decide os efeitos e chama a DLL.
- Para portar para outro jogo, reaproveite a DLL e escreva só um `mod.c` novo.

## 2. Ferramentas (Windows, sem Visual Studio)

| Ferramenta | Como instalar | Observação |
|---|---|---|
| LLVM **18.1.8** | `winget install --id LLVM.LLVM --version 18.1.8` | A 19.1.0 gera MIPS errado. O clang e o ld.lld vêm daqui. |
| make | `winget install --id ezwinports.make` | Usado pelo Makefile do template. |
| zig | `winget install --id zig.zig` | Compila a DLL x64: `zig cc -shared -target x86_64-windows-gnu`. |
| RecompModTool | release `mod-tool-release` do N64Recomp, asset `RecompModTool.exe` | Baixado automaticamente pelo `build.ps1`. |

Depois do winget, o PATH só é atualizado num terminal novo. O LLVM fica em `C:\Program Files\LLVM\bin`.

## 3. Template de mod de cada recomp

- SF64: `sonicdcer/SF64RecompModTemplate`. Zelda MM: `Zelda64Recomp/MMRecompModTemplate`. Os outros recomps têm templates parecidos.
- Os submódulos (decomp + syms) precisam estar **no commit fixado pelo template**. Sem git, consulte
  `https://api.github.com/repos/<dono>/<template>/contents/<pasta>` (o campo `sha` é o commit) e baixe
  `https://codeload.github.com/<dono>/<repo>/zip/<sha>`.
- A documentação geral de mods está em https://hackmd.io/fMDiGEJ9TBSjomuZZOgzNg

## 4. DLL nativa dentro de um mod

**`mod.toml`:**
```toml
native_libraries = [
    { name = "n64recomp_dualsense", funcs = [ "ds_rumble", "ds_set_trigger", ... ] }
]
```
A DLL fica **ao lado do `.nrm`** na pasta `mods`, com o mesmo nome declarado.

**No `mod.c`:** use `RECOMP_IMPORT(".", void ds_rumble(int left, int right, int ms));`. O `"."` indica a biblioteca do próprio mod.

**Na DLL:** cada função tem a assinatura `void f(uint8_t* rdram, recomp_context* ctx)`.
- Os argumentos inteiros chegam em `ctx->r4`, `r5`, `r6` e `r7`, então são **no máximo 4 por chamada**. Se precisar de mais, empacote em bits.
- O retorno vai em `ctx->r2`.
- Exporte `uint32_t recomp_api_version = 1;`.
- A struct `recomp_context` está em `offline_build/mod_recomp.h` do template.
- Ponteiros vindos do jogo são endereços da RDRAM. Prefira passar valores, não ponteiros.

Para conferir as exportações: `llvm-readobj --coff-exports arquivo.dll`. Para ver se a DLL carregou: `(Get-Process <jogo>).Modules`.

## 5. Falando com o DualSense: use o SDL2 do recomp

- **Não abra o controle por HID direto**, porque isso disputa com o recomp. A DLL pega `GetModuleHandleA("SDL2.dll")` e carrega as funções com `GetProcAddress`.
- Para achar o controle: percorra os joysticks, filtre `SDL_GameControllerTypeForIndex == 7` (PS5) e pegue `SDL_GameControllerFromInstanceID`, que é o mesmo controle que o recomp já abriu.
- **Vibração: NÃO use `SDL_GameControllerRumble` no mod.** O recomp chama essa função com 0 sempre que o jogo não
  vibra, o que apaga a vibração do mod na hora. Isso só aparece com `rumble_strength` = 0; com 100, a vibração
  do jogo mascara o problema. Mande os motores no próprio bloco de efeitos:
  - `enableBits1 |= 0x01|0x02` e `enableBits3 |= 0x04`;
  - `rumbleLeft` (motor esquerdo, forte) e `rumbleRight` (motor direito, mais fino; compense uns 25%);
  - para parar, envie o bloco sem esses bits.
- **Gatilhos e lightbar:** `SDL_GameControllerSendEffect(pad, bloco, 47)`. O layout do bloco de 47 bytes:
  - byte 0 `enableBits1`: `0x04` = gatilho direito, `0x08` = gatilho esquerdo
  - byte 1 `enableBits2`: `0x04` = cor da lightbar
  - bytes 10–20: gatilho R2 (11 bytes). Bytes 21–31: gatilho L2.
  - bytes 44–46: RGB da lightbar
- **Modos de gatilho** (primeiro byte dos 11):
  - `0x05`: desligado
  - `0x01, início, força`: resistência contínua
  - `0x02, início, fim, força`: parede ou trecho duro
  - `0x06, frequência, força, início`: vibração
- Envie o bloco **só quando mudar**, para não inundar o USB.
- Desligar a vibração nativa do jogo (`rumble_strength`) evita conflito com a vibração do mod.

### 5.1 Vibração HD (atuadores voice-coil), só por USB

- Por USB, o DualSense aparece no Windows como uma **placa de som de 4 canais a 48 kHz**:
  - canais 1 e 2: alto-falante e fone do controle
  - canais 3 e 4: atuadores esquerdo e direito
- A vibração HD é **áudio**: ondas de 30 a 400 Hz escritas nos canais 3 e 4. Por Bluetooth o Windows não expõe esses canais.
- A DLL usa a API de áudio do **próprio SDL2** do recomp:
  - procura o dispositivo com "DualSense" ou "Wireless Controller" no nome;
  - abre com `SDL_AUDIO_ALLOW_CHANNELS_CHANGE` e **confere se `have.channels == 4`**. Se o Windows deixou o controle em estéreo, ela desiste, senão a vibração tocaria como som no alto-falante.
- O endpoint de áudio pode levar 1 a 2 s para aparecer depois de conectar. Tente de novo a cada ~2 s.
- **O Windows pode deixar a saída "Alto-falantes (DualSense Wireless Controller)" desativada** (no caso real, só o
  microfone aparecia). Peça ao usuário para ativá-la em Som → Todos os dispositivos, **sem** torná-la o
  dispositivo padrão. O log da DLL (`n64recomp_dualsense.log` ao lado dela) lista o que o SDL enxerga.
- Com o HD ativo, chame `SDL_GameControllerRumble(pad, 0, 0, 0)`: a vibração HID compete pelos mesmos motores.
  - Também vale zerar o `rumble_strength` do recomp.
- O áudio do jogo continua no dispositivo padrão do Windows, sem conflito.
- Sintetizador (`ds_haptic`):
  - formas DECAY (seno que morre), FLAT (seno constante com fade de 5 ms) e NOISE (ruído passa-baixa);
  - até 16 vozes, mais 4 tons contínuos (`ds_haptic_loop`) com suavização para não estalar;
  - callback de 256 amostras (~5 ms de latência), protegido por `CRITICAL_SECTION`.
- Guia de sensação:

  | Frequência | Sensação | Usado para |
  |---|---|---|
  | 35–55 Hz | soco grave | dano, bomba, batimento |
  | 120–150 Hz (ruído) | aspereza, metal | impactos |
  | 200–250 Hz | "tic" seco | tiros |
  | 300–400 Hz | "ting" | reflexo |

### 5.2 Devolver o controle ao normal ao sair

O controle guarda o último estado: lightbar, gatilhos travados. Ao fechar o jogo, a DLL envia
"gatilhos soltos + lightbar azul + vibração zero".
- O caminho principal é `SDL_AddEventWatch`, que reage ao `SDL_QUIT` (0x100).
- **Não** mexa no controle no `DllMain` durante o encerramento do processo (`reserved != NULL`): as outras threads
  já morreram e uma trava do SDL pode estar presa, o que travaria o fechamento.

### 5.3 Áudio do jogo no alto-falante do controle (rádio)

Ainda em teste (v0.1 do mod `radio/`). O que se sabe até aqui:

- **Separar o som certo.** Nos jogos com o motor de áudio da Nintendo (SF64, Zelda, Mario Kart...),
  `AudioSynth_DoOneAudioUpdate` mistura todas as notas. Cada `gNotes[i].playbackState.parentLayer->channel->seqPlayer`
  diz de qual tocador a nota veio. No SF64, as vozes têm tocador próprio (`SEQ_PLAYER_VOICE`).
  - O patch (`RECOMP_PATCH`) mistura primeiro só as notas de voz e salva; depois faz a mistura normal sem elas.
  - Se a nota está "soltando" (`parentLayer == NO_LAYER`), use `prevParentLayer`.
- **Armadilha do RSP.** O RSP do Recomp corta os endereços de DMA em 16 MB (`dram_addr &= 0xFFFFF8`), e a
  memória dos mods fica em `0x81000000+`.
  - Um `aSaveBuffer` para um array do mod escreve **por cima da RAM do jogo**.
  - Grave sempre abaixo de `0x81000000`. O Recomp dá 8 MB ao jogo (`osMemSize`), e jogos de 4 MB (como o SF64)
    deixam `0x80400000-0x80800000` livre (só a tela de erro usa o topo). Aqui usamos `0x80700000`. Na primeira
    vez, confira se a faixa está zerada; se não estiver, desative.
  - **Não** use a "sobra" de `gAiBuffers`: o SF64 atualiza o áudio 30x/s e ocupa ~2130 das 2720 amostras.
    Gravar ali misturou o áudio inteiro do jogo no controle, todo picotado.
- **Momento da leitura.** A lista de comandos só roda depois. Entregue o buffer de 2 atualizações atrás:
  o jogo gira 3 buffers, então ele já está pronto e ainda não foi reusado.
- **Na DLL.** Leia a RDRAM com halfwords em `endereço ^ 2`.
  - Converta para 48 kHz (interpolação linear) e coloque numa fila circular.
  - O callback de áudio escreve a fila nos canais 0/1.
  - Se a fila passar de ~200 ms, corte o atraso (os relógios do jogo e do controle diferem um pouco).
- **Rotear dentro do controle:** bloco de efeitos, `enableBits1 |= 0x80 | 0x20 | 0x10`.
  - Volumes no byte 4 (fone) e no byte 5 (alto-falante).
  - Byte 7, bits 4-5 = caminho de saída: 0 = canais 1/2 no fone; 3 = canal 2 no alto-falante.
- **Mods que dependem de outro mod.** Dois mods não carregam a mesma DLL. O mod com a DLL expõe
  `RECOMP_EXPORT` (ex.: `dsx_speaker_push`), e o outro usa `RECOMP_IMPORT("id_do_mod", ...)` com
  `dependencies = [ "id_do_mod:versão" ]` no `mod.toml`.

## 6. Achando eventos na decomp

- **Por frame:** `RECOMP_HOOK_RETURN("<função de update/display>")`. No SF64 é `Display_Update`. Leia o estado: vida, medidores, botões em `gInputHold`.
- **Eventos pontuais:** `RECOMP_HOOK("<função>")`. O gancho recebe os mesmos argumentos da função original. Procure funções de dano (`*ApplyDamage*`, `*Damage*`), de tiro e de explosão.
- **Truque do som:** um gancho em `Audio_PlaySfx` (ou equivalente) com filtro por ID pega eventos espalhados em dezenas de lugares. No SF64, o reflexo no giro é `NA_SE_ROLLING_REFLECT = 0x09007011`.
- **Lado ou direção:** procure parâmetros como `side` ou `direction`. No SF64, `Player_DamageWings(side)` usa 1 = asa direita e 2 = asa esquerda.
- **Ordem dos eventos:** junte os eventos do frame e decida no fim dele. Por exemplo, o dano chega antes de se saber qual asa foi atingida.
- **Contadores:** detecte mudanças no próprio estado. Exemplo: a bomba é detectada quando o contador `gBombCount` diminui.
- **Nomes de funções:** o RecompModTool recusa nomes que não existem no ROM. Use os nomes da decomp **no commit do template**.
- **Gravador de eventos:** em vez de adivinhar, grave a partida. A DLL exporta `ds_event(kind, id, a, b)`, que só escreve linhas `ms,kind,id,a,b` em `n64recomp_dualsense_events.csv`; o significado dos números fica no mod de cada jogo. No SF64 o mod grava todo `Audio_PlaySfx` (id do som, contexto fase/forma/estado, distância aproximada pela `sfxSource`), dano, asa, bomba, troca de tela e um **marcador quando o jogador aperta Start**. `analysis/analisar-eventos.ps1` cruza os IDs com `sfx.h` da decomp e lista os sons por fase e o que aconteceu antes de cada marcador. Para outro jogo, troque os caminhos de `sfx.h`, as tabelas de fases/formas e o gancho do som.

## 7. Checklist para portar para outro jogo

1. Baixar o template do recomp, com a decomp e os syms nos commits fixados.
2. Copiar `native/` (a DLL genérica) e o `build.ps1`, ajustando o caminho do jogo.
3. Escrever o `mod.c`: um gancho por frame para gatilhos e lightbar, e ganchos de eventos para vibração.
4. Ajustar `game_id`, `id`, `mod_filename` e as opções de configuração no `mod.toml`.
5. Ver o mapeamento de botões em `controls.json`. No SDL, os gatilhos são os eixos 4 (L2) e 5 (R2).
6. Compilar, copiar para `mods`, ativar no menu e confirmar que a DLL aparece nos módulos do processo.
7. Testar no controle e calibrar as intensidades.

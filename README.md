# SF64 DualSense (fase 1)

Mod para o **Star Fox 64: Recompiled** que usa os recursos do DualSense:

| Recurso | Comportamento |
|---|---|
| Gatilho de boost (R2 por padrão) | Resistência leve. Vibra como turbina enquanto acelera. |
| Gatilho de freio (L2 por padrão) | Resistência mais pesada, que aumenta ao frear. |
| Medidor esgotado | Os dois gatilhos ficam com uma "parede" dura (sem boost/freio disponível). |
| Lightbar | Cor do escudo: verde > amarelo > vermelho. Pulsa no escudo crítico, fica branca ao levar dano, vermelha piscando quando abatido, azul nos menus. |
| Vibração | Tique curto em cada tiro, pancada proporcional ao dano, tremor longo na smart bomb. |

As opções ficam no menu de mods do jogo: layout dos gatilhos, intensidade e lightbar.

## Como funciona

- `mod/src/mod.c`: toda a lógica **específica do Star Fox 64**. Usa ganchos em `Display_Update`
  (estado de cada frame), `Player_ApplyDamage`, `Player_DamageWings`, `Audio_PlaySfx` e `Player_ArwingLaser`.
- `mod/include/dualsense.h` + `native/n64recomp_dualsense.c`: a parte **genérica**, reutilizável em qualquer
  recomp. A DLL usa o **SDL2.dll que o próprio Recomp já carrega**, então não disputa o controle com o jogo.
- Para portar para outros jogos, veja o [PORTING.md](PORTING.md).

## Ferramentas (uma vez só)

Rode no PowerShell:

```powershell
winget install --id LLVM.LLVM --version 18.1.8
```
```powershell
winget install --id ezwinports.make
```
```powershell
winget install --id zig.zig
```

Use o LLVM **18.1.8**, porque o 19.1.0 tem bug com MIPS. Feche e reabra o terminal para atualizar o PATH.
Se o `clang` não for encontrado, adicione `C:\Program Files\LLVM\bin` ao PATH.

O `RecompModTool` é baixado automaticamente pelo script na primeira compilação.

## Baixar o código

A decomp do Star Fox 64 e os símbolos vêm como submódulos (commits fixados pelo template oficial):

```powershell
git clone --recursive <url-do-repositorio>
```

## Compilar e instalar

```powershell
powershell -ExecutionPolicy Bypass -File "$env:USERPROFILE\Downloads\SF64DualSense\build.ps1"
```

Isso copia `sf64_dualsense.nrm`, `sf64_dualsense_radio.nrm` e `n64recomp_dualsense.dll` para
`C:\Recomp Library\Star Fox 64 Recompiled\mods`. Depois, ative os mods no menu de mods.

## Mod separado: Rádio no DualSense (experimental, v0.1)

`radio/` toca as vozes do rádio (Falco, Peppy, Slippy, ROB...) no alto-falante ou no fone do DualSense.
- Depende do mod DualSense Features 0.4.0, que fornece o áudio do controle.
- Opções no menu: onde as vozes tocam (controle, controle e TV, ou só TV), volume no controle e saída
  (alto-falante ou fone).
- Requer cabo USB e a saída "Alto-falantes (DualSense Wireless Controller)" ativada no Windows.
  Ela não deve ser o dispositivo padrão.

## Gravador de eventos (para criar novas vibrações)

1. No menu do mod, ligue **Registrar eventos**.
2. Jogue normalmente. Logo depois de um momento em que sentir falta de vibração, aperte **Start** (pausa): isso
   grava um marcador.
3. Feche o jogo e rode:
   ```powershell
   powershell -ExecutionPolicy Bypass -File .\analysis\analisar-eventos.ps1
   ```
   O relatório sai em `mods\n64recomp_dualsense_events.relatorio.txt`: sons mais frequentes por fase (com o nome
   `NA_SE_*` da decomp) e, para cada marcador, o que aconteceu nos 2,5 s anteriores.

O CSV é recriado a cada vez que o jogo abre. Desligue a opção quando terminar.

## Dicas

- Recomendado: em *Settings > Controls*, baixar o **rumble_strength** do jogo, para a vibração original não
  sobrescrever a do mod.
- Se boost e freio estiverem trocados, mude "Gatilhos adaptativos" no menu do mod.
- `_ref/` contém o código de referência baixado e pode ser apagado.


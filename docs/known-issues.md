# Erros conhecidos — Atv8 Logger

## 1. Acelerometro MMA8451Q intermitente: "Could not get WHOAMI value"

**Status:** em investigacao (nao resolvido).

### Sintoma

Em alguns boots a thread de aquisicao nunca inicia: `device_is_ready(accel_dev)`
retorna falso e o programa imprime apenas:

```
[00:00:00.001,000] <err> logger_app: Acelerometro MMA8451Q nao disponivel
```

Investigando o log completo (sem filtrar pelas primeiras linhas), a causa raiz
aparece um nivel abaixo, vinda do proprio driver do Zephyr, **antes** do banner
de boot:

```
[00:00:00.001,000] <err> FXOS8700: Could not get WHOAMI value
*** Booting Zephyr OS build zephyr-v40200 ***
=== Atividade 8 - Aquisicao de Dados em Tempo Real ===
Fonte: Acelerometro MMA8451Q, eixo Z | Filtro FIR: ATIVADO
Formato dos dados: seq,timestamp_ms,valor_milli_(m/s^2)
[00:00:00.001,000] <err> logger_app: Acelerometro MMA8451Q nao disponivel
```

Log completo: `logs/FIR_1_WHOAMI_COM8_2026_06_24.21.53.31.935.txt`.

"Could not get WHOAMI value" e logado quando a transacao I2C de leitura do
registrador WHOAMI falha (retorno de erro no barramento), nao quando o valor
lido nao corresponde a um ID conhecido (esse caso loga "Unknown Device ID
0x..").

### Caracteristica intermitente

O mesmo board, ~11 minutos antes, completou o boot normalmente com o
acelerometro funcionando (aquisicao e comunicacao rodando, dados sendo
publicados) — ver `logs/FIR_0_COM8_2026_06_24.21.42.02.929.txt`. Ou seja, a
falha nao e permanente/sistematica: ocorre em alguns power-ups e nao em
outros, no mesmo hardware e firmware equivalente.

### O que ja foi verificado (descartado como causa)

- `zephyr/prj.conf`, devicetree (`frdm_kl25z.dts`) e Kconfig do build
  (`.pio/build/frdm_kl25z/zephyr/.config`) checados: `CONFIG_FXOS8700=y`,
  `CONFIG_I2C_MCUX=y`, `CONFIG_DT_HAS_NXP_FXOS8700_ENABLED=y`, no mma8451q
  (`mma8451q@1d`, end. 0x1D) com status `okay`, pinctrl I2C0 em PTE24
  (SCL)/PTE25 (SDA). Tudo isso e suporte de placa padrao do Zephyr/NXP, nao
  foi modificado por este projeto.
- Build limpo compila e linka sem erro (`pio.exe run`, SUCCESS).

### Hipoteses ainda nao testadas

- Falha de borda no momento exato do power-up (o driver le o WHOAMI ~1ms
  apos boot, antes de qualquer estabilizacao adicional de alimentacao/clock).
- Conexao USB/alimentacao instavel entre power-ups (afeta os pull-ups do
  barramento I2C0).
- Possivel problema fisico intermitente no proprio chip/solda do board.

### Proximo passo de diagnostico

Foi adicionado temporariamente ao `zephyr/prj.conf`:

```
CONFIG_SHELL=y
CONFIG_I2C_SHELL=y
```

(RAM sobe para ~91.8% de uso — ainda cabe no KL25Z, mas e justo.)

Com isso, apos flashar, e possivel rodar no shell serial:

```
i2c scan I2C_0
```

para confirmar, de forma independente do driver do sensor, se o endereco
`0x1d` responde no barramento durante uma falha. Resultado ainda nao
coletado. **Remover essas duas linhas do `prj.conf` apos a investigacao.**

---

## 2. Taxa alta de mensagens descartadas no canal de Logging (sem filtro FIR)

**Status:** observado, esperado fazer parte da analise do relatorio (nao e bug).

Na execucao com `USE_FIR_FILTER 0` que funcionou (`logs/FIR_0_COM8_2026_06_24.21.42.02.929.txt`),
o canal de `LOG_INF` (processado em modo deferred) descarta um numero grande
de mensagens por overflow do buffer de log:

```
--- 4 messages dropped ---
--- 12 messages dropped ---
--- 20 messages dropped ---
```

O canal de dados via `printk` (lido pelo `scripts/visualize.py`) nao sofre
esse descarte do mesmo jeito — ele e o canal primario, o Logging e usado
apenas para investigar perda de mensagens em taxas de aquisicao altas (ver
enunciado e `src/main.c`). Isso e o comportamento que o relatorio da Atv8
deveria documentar comparando com e sem filtro FIR.

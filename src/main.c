/*
 * Atividade 8 — Aquisicao de Dados em Tempo Real
 * Fonte de dados: acelerometro onboard MMA8451Q, eixo Z.
 * Uma thread de aquisicao roda o mais rapido possivel e envia cada
 * amostra (numero de sequencia + timestamp) para uma thread de
 * comunicacao via fila de mensagens. Um filtro FIR (media movel) pode
 * ser habilitado em tempo de compilacao para comparar a taxa de
 * aquisicao com e sem filtro. A thread de comunicacao usa printk
 * (canal de dados, lido pelo script Python) e LOG_INF (canal usado
 * para investigar perda de mensagens em taxas de aquisicao altas).
 */
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/sys/printk.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(logger_app, LOG_LEVEL_INF);

#define ACCEL_NODE          DT_NODELABEL(mma8451q)

/* Habilite (1) para aplicar o filtro FIR antes de enviar a amostra */
#define USE_FIR_FILTER      0

#define FIR_TAPS             5
#define QUEUE_DEPTH          32
#define RATE_REPORT_SAMPLES  200   /* relata a taxa medida a cada N amostras */

struct sample_msg {
    uint32_t seq;
    uint32_t timestamp_ms;
    int32_t  value_milli_ms2;   /* aceleracao no eixo Z, em milli-(m/s^2) */
};

K_MSGQ_DEFINE(sample_queue, sizeof(struct sample_msg), QUEUE_DEPTH, 4);

static const struct device *accel_dev = DEVICE_DT_GET(ACCEL_NODE);

#if USE_FIR_FILTER
static int32_t fir_apply(int32_t novo_valor)
{
    static int32_t historico[FIR_TAPS];
    static int idx;
    int64_t soma = 0;

    historico[idx] = novo_valor;
    idx = (idx + 1) % FIR_TAPS;

    for (int i = 0; i < FIR_TAPS; i++) {
        soma += historico[i];
    }
    return (int32_t)(soma / FIR_TAPS);
}
#endif

static void thread_aquisicao(void *p1, void *p2, void *p3)
{
    struct sensor_value z;
    uint32_t seq = 0;
    uint32_t janela_inicio = k_uptime_get_32();

    if (!device_is_ready(accel_dev)) {
        LOG_ERR("Acelerometro MMA8451Q nao disponivel");
        return;
    }

    while (1) {
        if (sensor_sample_fetch(accel_dev) == 0) {
            sensor_channel_get(accel_dev, SENSOR_CHAN_ACCEL_Z, &z);

            int32_t valor = z.val1 * 1000 + z.val2 / 1000; /* m/s^2 -> milli-(m/s^2) */

#if USE_FIR_FILTER
            valor = fir_apply(valor);
#endif

            struct sample_msg msg = {
                .seq             = seq++,
                .timestamp_ms    = k_uptime_get_32(),
                .value_milli_ms2 = valor,
            };

            /* Nao bloqueia: se a fila estiver cheia, descarta a amostra mais
             * antiga para nao atrasar a aquisicao por causa da comunicacao. */
            if (k_msgq_put(&sample_queue, &msg, K_NO_WAIT) != 0) {
                struct sample_msg descartada;

                k_msgq_get(&sample_queue, &descartada, K_NO_WAIT);
                k_msgq_put(&sample_queue, &msg, K_NO_WAIT);
            }

            if (seq % RATE_REPORT_SAMPLES == 0) {
                uint32_t agora = k_uptime_get_32();
                uint32_t delta = agora - janela_inicio;
                uint32_t taxa_hz = delta > 0 ? (1000U * RATE_REPORT_SAMPLES / delta) : 0U;

                printk("# Taxa de aquisicao medida: %u Hz (filtro %s)\n",
                       taxa_hz, USE_FIR_FILTER ? "ON" : "OFF");
                janela_inicio = agora;
            }
        }
    }
}

static void thread_comunicacao(void *p1, void *p2, void *p3)
{
    struct sample_msg msg;

    while (1) {
        k_msgq_get(&sample_queue, &msg, K_FOREVER);

        /* Canal de dados para o script Python (visualizacao em tempo real) */
        printk("%u,%u,%d\n", msg.seq, msg.timestamp_ms, msg.value_milli_ms2);

        /* Canal de logging — usado para investigar perda de mensagens
         * em taxas de aquisicao mais altas (ver relatorio, secao Logging) */
        LOG_INF("seq=%u t=%u val=%d", msg.seq, msg.timestamp_ms, msg.value_milli_ms2);
    }
}

K_THREAD_DEFINE(aquisicao_tid,   1024, thread_aquisicao,   NULL, NULL, NULL, 5, 0, 0);
K_THREAD_DEFINE(comunicacao_tid, 1024, thread_comunicacao, NULL, NULL, NULL, 7, 0, 0);

int main(void)
{
    printk("=== Atividade 8 - Aquisicao de Dados em Tempo Real ===\n");
    printk("Fonte: Acelerometro MMA8451Q, eixo Z | Filtro FIR: %s\n",
           USE_FIR_FILTER ? "ATIVADO" : "DESATIVADO");
    printk("Formato dos dados: seq,timestamp_ms,valor_milli_(m/s^2)\n");
    return 0;
}

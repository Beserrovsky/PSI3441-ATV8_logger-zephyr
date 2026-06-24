#!/usr/bin/env python3
"""
Visualizacao em tempo real dos dados da Atividade 8 (Aquisicao de Dados).

Le linhas no formato "seq,timestamp_ms,valor" da porta serial da
FRDM-KL25Z e plota o sinal (aceleracao no eixo Z) em tempo real.

Uso:
    python visualize.py [porta] [baudrate]

Exemplo:
    python visualize.py COM5 115200

Dependencias:
    pip install pyserial matplotlib
"""
import collections
import re
import sys

import serial
import matplotlib.pyplot as plt
import matplotlib.animation as animation

LINE_RE = re.compile(r"^(\d+),(\d+),(-?\d+)$")
WINDOW_SIZE = 500  # numero de amostras mostradas no grafico


def main():
    port = sys.argv[1] if len(sys.argv) > 1 else "COM5"
    baud = int(sys.argv[2]) if len(sys.argv) > 2 else 115200

    ser = serial.Serial(port, baud, timeout=1)

    timestamps = collections.deque(maxlen=WINDOW_SIZE)
    values = collections.deque(maxlen=WINDOW_SIZE)

    fig, ax = plt.subplots()
    line, = ax.plot([], [])
    ax.set_xlabel("Tempo (ms)")
    ax.set_ylabel("Aceleracao Z (milli-(m/s^2))")
    ax.set_title("Atividade 8 - Aquisicao de Dados em Tempo Real")

    def update(_frame):
        while ser.in_waiting:
            raw = ser.readline().decode(errors="ignore").strip()
            match = LINE_RE.match(raw)
            if not match:
                continue  # ignora linhas de log/relatorio de taxa
            _seq, t_ms, value = match.groups()
            timestamps.append(int(t_ms))
            values.append(int(value))

        if timestamps:
            line.set_data(timestamps, values)
            ax.set_xlim(timestamps[0], timestamps[-1] + 1)
            ax.set_ylim(min(values) - 50, max(values) + 50)
        return line,

    ani = animation.FuncAnimation(fig, update, interval=50)
    plt.show()


if __name__ == "__main__":
    main()

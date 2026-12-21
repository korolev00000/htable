import csv
import os
from collections import defaultdict
import matplotlib.pyplot as plt

RESULTS_DIR = "tests/results"
PLOTS_DIR = "tests/plots"
os.makedirs(PLOTS_DIR, exist_ok=True)

METHOD_LABELS = {
    "chain": "Метод цепочек",
    "double_hash": "Двойное хеширование",
    "robin_hood": "Робин Гуд",
    "bounded_rh": "Модифиц. Робин Гуд",
}

METHOD_STYLES = {
    "chain":       {"color": "#1f77b4", "marker": "o", "linestyle": "-"},
    "double_hash": {"color": "#ff7f0e", "marker": "s", "linestyle": "--"},
    "robin_hood":  {"color": "#2ca02c", "marker": "^", "linestyle": "-."},
    "bounded_rh":  {"color": "#d62728", "marker": "D", "linestyle": "-"},
}

METHOD_ORDER = ["chain", "double_hash", "robin_hood", "bounded_rh"]

plt.rcParams.update({
    "font.size": 11,
    "axes.grid": True,
    "grid.alpha": 0.35,
    "grid.linestyle": "--",
})


def read_csv(filename):
    path = os.path.join(RESULTS_DIR, filename)
    with open(path, newline="", encoding="utf-8") as f:
        return list(csv.DictReader(f))


def plot_exp1():
    rows = read_csv("exp1_load_factor.csv")
    data = defaultdict(list)
    for r in rows:
        data[r["method"]].append({
            "alpha": float(r["alpha"]),
            "insert_ns": float(r["insert_ns"]),
            "find_hit_ns": float(r["find_hit_ns"]),
            "find_miss_ns": float(r["find_miss_ns"]),
            "remove_ns": float(r["remove_ns"]),
        })

    metrics = [
        ("insert_ns", "Вставка"),
        ("find_hit_ns", "Поиск существующего ключа"),
        ("find_miss_ns", "Поиск отсутствующего ключа"),
        ("remove_ns", "Удаление"),
    ]

    fig, axes = plt.subplots(2, 2, figsize=(11, 8))
    for ax, (key, title) in zip(axes.flat, metrics):
        for m in METHOD_ORDER:
            pts = sorted(data[m], key=lambda x: x["alpha"])
            xs = [p["alpha"] for p in pts]
            ys = [p[key] for p in pts]
            ax.plot(xs, ys, label=METHOD_LABELS[m], linewidth=2, **METHOD_STYLES[m])
        ax.set_title(title)
        ax.set_xlabel("Коэффициент заполнения α")
        ax.set_ylabel("Время на операцию, нс")
        ax.legend(fontsize=9)

    fig.tight_layout(rect=[0, 0, 1, 0.96])
    fig.savefig(os.path.join(PLOTS_DIR, "exp1_load_factor.png"), dpi=300)
    plt.close(fig)


def plot_exp2():
    rows = read_csv("exp2_scaling.csv")
    data = defaultdict(list)
    for r in rows:
        data[r["method"]].append({
            "n": int(r["n"]),
            "insert_ns": float(r["insert_ns"]),
            "find_hit_ns": float(r["find_hit_ns"]),
            "find_miss_ns": float(r["find_miss_ns"]),
            "remove_ns": float(r["remove_ns"]),
        })

    metrics = [
        ("insert_ns", "Вставка"),
        ("find_hit_ns", "Поиск существующего ключа"),
        ("find_miss_ns", "Поиск отсутствующего ключа"),
        ("remove_ns", "Удаление"),
    ]

    fig, axes = plt.subplots(2, 2, figsize=(11, 8))
    for ax, (key, title) in zip(axes.flat, metrics):
        for m in METHOD_ORDER:
            pts = sorted(data[m], key=lambda x: x["n"])
            xs = [p["n"] / 1000.0 for p in pts]
            ys = [p[key] for p in pts]
            ax.plot(xs, ys, label=METHOD_LABELS[m], linewidth=2, **METHOD_STYLES[m])
        ax.set_title(title)
        ax.set_xlabel("Количество элементов N, тыс.")
        ax.set_ylabel("Время на операцию, нс")
        ax.legend(fontsize=9)

    fig.tight_layout(rect=[0, 0, 1, 0.96])
    fig.savefig(os.path.join(PLOTS_DIR, "exp2_scaling.png"), dpi=300)
    plt.close(fig)


def plot_exp3():
    rows = read_csv("exp3_workloads.csv")
    by_sc = defaultdict(dict)
    for r in rows:
        by_sc[r["scenario"]][r["method"]] = {
            "primary_ns": float(r["primary_ns"]),
            "find_hit_ns": float(r["find_hit_ns"]),
            "find_miss_ns": float(r["find_miss_ns"]),
        }

    scenarios = [
        ("random", "Случайные ключи", "Вставка"),
        ("churn", "Чередование вставок и удалений", "Цикл вставка/удаление"),
        ("clustered", "Кластеризованная хеш-функция", "Вставка"),
    ]

    fig, axes = plt.subplots(1, 3, figsize=(14, 4.8))
    bar_w = 0.25
    x_pos = list(range(len(METHOD_ORDER)))
    short_labels = ["Цепочки", "Двойное\nхешир.", "Робин\nГуд", "Модиф.\nРГ"]

    for ax, (sc_key, sc_title, primary_label) in zip(axes, scenarios):
        y1 = [by_sc[sc_key][m]["primary_ns"] for m in METHOD_ORDER]
        y2 = [by_sc[sc_key][m]["find_hit_ns"] for m in METHOD_ORDER]
        y3 = [by_sc[sc_key][m]["find_miss_ns"] for m in METHOD_ORDER]

        ax.bar([x - bar_w for x in x_pos], y1, width=bar_w, label=primary_label, color="#4c72b0")
        ax.bar(x_pos, y2, width=bar_w, label="Успешный поиск", color="#55a868")
        ax.bar([x + bar_w for x in x_pos], y3, width=bar_w, label="Неуспешный поиск", color="#c44e52")

        ax.set_title(sc_title)
        ax.set_xticks(x_pos)
        ax.set_xticklabels(short_labels, fontsize=9)
        ax.set_ylabel("Время на операцию, нс")
        ax.legend(fontsize=8)

    fig.tight_layout(rect=[0, 0, 1, 0.94])
    fig.savefig(os.path.join(PLOTS_DIR, "exp3_workloads.png"), dpi=300)
    plt.close(fig)


def plot_exp4():
    rows = read_csv("exp4_hybrid_params.csv")
    by_c = defaultdict(list)
    for r in rows:
        by_c[int(r["overflow_cap"])].append({
            "d_max": int(r["d_max"]),
            "insert_ns": float(r["insert_ns"]),
            "find_hit_ns": float(r["find_hit_ns"]),
            "find_miss_ns": float(r["find_miss_ns"]),
            "rehash_count": int(r["rehash_count"]),
            "final_overflow": int(r["final_overflow"]),
        })

    c_styles = {
        8:  {"color": "#1f77b4", "marker": "o", "linestyle": "--"},
        16: {"color": "#2ca02c", "marker": "s", "linestyle": "-"},
        32: {"color": "#d62728", "marker": "^", "linestyle": "-."},
    }

    fig, axes = plt.subplots(2, 2, figsize=(11, 8))
    panels = [
        ("insert_ns", "Среднее время вставки", "Время, нс"),
        ("find_hit_ns", "Среднее время успешного поиска", "Время, нс"),
        ("find_miss_ns", "Среднее время неуспешного поиска", "Время, нс"),
        ("rehash_count", "Количество перехеширований", "Число перехеширований"),
    ]

    for ax, (key, title, ylabel) in zip(axes.flat, panels):
        for c_cap in sorted(by_c.keys()):
            pts = sorted(by_c[c_cap], key=lambda x: x["d_max"])
            xs = [p["d_max"] for p in pts]
            ys = [p[key] for p in pts]
            ax.plot(xs, ys, label=f"C_пер = {c_cap}", linewidth=2, **c_styles[c_cap])
        ax.set_title(title)
        ax.set_xlabel("Предельное смещение d_max")
        ax.set_ylabel(ylabel)
        ax.set_xticks([4, 8, 12, 16, 32])
        ax.legend(fontsize=9)

    fig.tight_layout(rect=[0, 0, 1, 0.95])
    fig.savefig(os.path.join(PLOTS_DIR, "exp4_hybrid_params.png"), dpi=300)
    plt.close(fig)


def plot_exp5():
    rows = read_csv("exp5_memory.csv")
    data = defaultdict(list)
    for r in rows:
        data[r["method"]].append({
            "n": int(r["n"]),
            "bytes_per_elem": float(r["bytes_per_elem"]),
            "total_mb": float(r["total_bytes"]) / (1024.0 * 1024.0),
        })

    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(11, 4.6))

    for m in METHOD_ORDER:
        pts = sorted(data[m], key=lambda x: x["n"])
        xs = [p["n"] / 1000.0 for p in pts]
        ys_bpe = [p["bytes_per_elem"] for p in pts]
        ys_mb = [p["total_mb"] for p in pts]
        ax1.plot(xs, ys_bpe, label=METHOD_LABELS[m], linewidth=2, **METHOD_STYLES[m])
        ax2.plot(xs, ys_mb, label=METHOD_LABELS[m], linewidth=2, **METHOD_STYLES[m])

    ax1.set_title("Расход памяти на один элемент")
    ax1.set_xlabel("Количество элементов N, тыс.")
    ax1.set_ylabel("Байт на элемент")
    ax1.legend(fontsize=9)

    ax2.set_title("Суммарный объем памяти структур таблицы")
    ax2.set_xlabel("Количество элементов N, тыс.")
    ax2.set_ylabel("Объем памяти, МБ")
    ax2.legend(fontsize=9)

    fig.tight_layout(rect=[0, 0, 1, 0.94])
    fig.savefig(os.path.join(PLOTS_DIR, "exp5_memory.png"), dpi=300)
    plt.close(fig)


if __name__ == "__main__":
    plot_exp1()
    plot_exp2()
    plot_exp3()
    plot_exp4()
    plot_exp5()
    print(f"Plots saved to {PLOTS_DIR}/")
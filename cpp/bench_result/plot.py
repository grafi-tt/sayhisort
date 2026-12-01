#!/usr/bin/env python3
import matplotlib.pyplot as plt
import numpy as np
import yaml


def load_result(f):
    y = yaml.safe_load(f)
    benches = []
    libs = []
    table = []
    first = True
    for bench, d in y.items():
        benches.append(bench)
        keys = []
        vals = []
        for k, v in d.items():
            if k.endswith("_profile"):
                continue
            keys.append(k)
            vals.append(v["elapsed_time_ms"])
        if first:
            libs = keys
        elif libs != keys:
            raise ValueError("Inconsistent libs")
        table.append(vals)
    return libs, benches, np.transpose(table)


def plot_data(filename, libs, benches, table, compiler):
    dpi = 144 
    fig, ax = plt.subplots(figsize=(1280/dpi, 800/dpi))
    plt.rcParams["font.family"] = ["M PLUS 2"]
    plt.xticks(fontfamily="M PLUS 2")

    ax.set_ymargin(0.02)
    ax.set_title(compiler, fontfamily="M PLUS 2")
    ax.set_xlabel("Elapsed time (ms, shorter is better)", fontfamily="M PLUS 2")
    ax.set_xlim(0, 140)

    yticks = np.arange(len(benches))
    ax.set_yticks(yticks, benches, fontfamily="M PLUS Code Latin 60")
    ax.invert_yaxis()
    ax.grid(True, axis="x", linestyle="dashed")

    tab20c = plt.color_sequences["tab20c"]
    groupheight = 0.75
    for i, lib in enumerate(libs):
        barcenter = (i - 0.5 * (len(libs) - 1)) * groupheight / len(libs)
        barheight = groupheight / len(libs)
        c = {"std::stable_sort": 4, "std::slice::sort": 4, "logsort": 8}.get(lib, i)
        ax.barh(yticks + barcenter, table[i], height=barheight, label=lib, color=tab20c[c])

    plt.rcParams["font.family"] = ["M PLUS Code Latin 60"]
    ax.legend(fontsize=11)
    fig.tight_layout()
    plt.savefig(filename, dpi=dpi)


def main():
    import matplotlib as mpl
    from pathlib import Path
    mpl.use("Agg")

    here = Path(__file__).resolve().parent
    rust = here.parent.parent / "rust" / "bench_result"
    for d, name, toolchain in [
        (here, "gcc", "GCC 16.2.1"),
        (here, "clang", "Clang 23.1.4"),
        (rust, "rust", "rustc 1.100.0"),
    ]:
        with open(d / f"{name}.yml") as f:
            libs, benches, table = load_result(f)
        title = f"Benchmark on Ryzen 9 9950X by 1.5M items of 64bit integers ({toolchain})"
        plot_data(d / f"{name}.png", libs, benches, table, title)

if __name__ == "__main__":
    main()

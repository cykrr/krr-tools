# barr

A hyper-efficient, zero-fork battery status monitor written in C. 

`barr` (derived from **krr**) is designed to provide real-time battery telemetry with the smallest possible resource footprint. Unlike shell scripts that fork `date` or `cat` every few seconds, `barr` performs direct syscalls and stays resident in memory.

## ⚡ Peak Performance Features
* **Zero Subshells:** No expensive process forking.
* **Native Time:** Uses C's `strftime` (equivalent to `printf %(...)T`).
* **Direct Sysfs:** Reads directly from `/sys/class/power_supply/`.
* **Flat Memory:** No dynamic allocation (`malloc`); constant RAM usage.

## 🛠 Building
Requires `gcc` or `clang`.

```bash
gcc -O3 barr.c -o barr

```

## 🚀 Usage

Simply run the binary. It is designed to be piped into status bars like `i3blocks`, `dwm`, or `swaybar`.

```bash
./barr

```

## 📂 Structure

* `barr.c`: The core logic.
* `Makefile`: Optimized build instructions.

---

*Part of the **rr** toolset.*

```

---

### A Small Optimization for your `barr.c`
If you want to make it even more "Peak C," you can use a **static buffer** and `snprintf` to ensure you never overflow your strings when reading from the kernel.

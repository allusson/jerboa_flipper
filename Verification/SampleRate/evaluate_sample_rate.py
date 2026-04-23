import csv
import glob
import re
import sys

try:
    import matplotlib.pyplot as plt
except ImportError:
    print("Error: matplotlib is not installed. Run 'pip install matplotlib'.")
    sys.exit(1)


MIN_MEAN_FREQ_HZ = 100.0
MAX_INTERP_ERROR_NM = 0.01


def load_trial(path):
    t, pos, torque = [], [], []
    with open(path, "r") as f:
        reader = csv.reader(f)
        try:
            next(reader)
        except StopIteration:
            return t, pos, torque
        for row in reader:
            if len(row) < 3:
                continue
            try:
                t.append(float(row[0]))
                pos.append(float(row[1]))
                torque.append(float(row[2]))
            except ValueError:
                continue
    return t, pos, torque


def max_abs_derivative(t, y):
    max_rate = 0.0
    for i in range(1, len(t)):
        dt = t[i] - t[i - 1]
        if dt <= 0:
            continue
        rate = abs(y[i] - y[i - 1]) / dt
        if rate > max_rate:
            max_rate = rate
    return max_rate


def analyze_trial(t, torque):
    # Intervals and basic stats
    intervals = [t[i] - t[i - 1] for i in range(1, len(t)) if t[i] - t[i - 1] > 0]
    duration = t[-1] - t[0]
    mean_freq = (len(t) - 1) / duration if duration > 0 else 0.0

    # Nominal interval = median of observed intervals (robust to outliers)
    sorted_iv = sorted(intervals)
    nominal = sorted_iv[len(sorted_iv) // 2] if sorted_iv else 0.0

    # A "dropped sample" is any interval exceeding 1.5x the nominal interval.
    drop_threshold = 1.5 * nominal
    dropped = 0
    for iv in intervals:
        if iv > drop_threshold:
            # Estimate number of missed samples within this gap
            dropped += int(round(iv / nominal)) - 1
    drop_rate = dropped / (len(t) + dropped) if (len(t) + dropped) > 0 else 0.0

    longest_gap = max(intervals) if intervals else 0.0

    # Worst-case linear-interpolation error across the longest gap:
    # bounded by (gap/2) * max|dT/dt| observed in clean regions.
    max_rate = max_abs_derivative(t, torque)
    interp_error = 0.5 * longest_gap * max_rate

    return {
        "n_samples": len(t),
        "duration": duration,
        "mean_freq": mean_freq,
        "nominal_interval": nominal,
        "dropped": dropped,
        "drop_rate": drop_rate,
        "longest_gap": longest_gap,
        "max_dT_dt": max_rate,
        "interp_error": interp_error,
    }


def main():
    # Accept either measure.cpp's native output name or renamed trial files.
    patterns = ["sample_rate_test_trial_*.csv", "*-TorqueMeasurement.csv"]
    files = []
    for p in patterns:
        files.extend(glob.glob(p))
    files = sorted(set(files))

    if not files:
        print("No CSV files found. Place measure.cpp outputs or "
              "'sample_rate_test_trial_*.csv' files in the current directory.")
        sys.exit(1)

    trial_re = re.compile(r"sample_rate_test_trial_(\d+)\.csv")

    trials = {}
    for i, path in enumerate(files, start=1):
        m = trial_re.search(path)
        trial_id = int(m.group(1)) if m else i
        t, pos, torque = load_trial(path)
        if len(t) < 2:
            print(f"Skipping {path}: insufficient samples.")
            continue
        trials[trial_id] = {
            "path": path,
            "t": t,
            "pos": pos,
            "torque": torque,
            "stats": analyze_trial(t, torque),
        }

    if not trials:
        print("No usable trial data.")
        sys.exit(1)

    print("=" * 98)
    print(" SAMPLING FREQUENCY VERIFICATION REPORT")
    print("=" * 98)
    print(f"{'Trial':<6} | {'Samples':<8} | {'Mean Hz':<9} | {'Dropped':<8} | "
          f"{'Drop %':<7} | {'Longest Gap (s)':<16} | {'Interp Err (Nm)':<16} | Result")
    print("-" * 98)

    overall_pass = True
    for trial_id in sorted(trials.keys()):
        s = trials[trial_id]["stats"]
        freq_ok = s["mean_freq"] >= MIN_MEAN_FREQ_HZ
        gap_ok = s["interp_error"] < MAX_INTERP_ERROR_NM
        passed = freq_ok and gap_ok
        if not passed:
            overall_pass = False
        result = "PASS" if passed else "FAIL"
        print(f"{trial_id:<6} | {s['n_samples']:<8} | {s['mean_freq']:<9.2f} | "
              f"{s['dropped']:<8} | {100*s['drop_rate']:<7.3f} | "
              f"{s['longest_gap']:<16.6f} | {s['interp_error']:<16.6f} | {result}")

    print("=" * 98)
    if overall_pass:
        print(f" FINAL RESULT: PASSED (all trials ≥ {MIN_MEAN_FREQ_HZ:.0f} Hz, "
              f"worst-case interpolation error < {MAX_INTERP_ERROR_NM} Nm)")
    else:
        print(" FINAL RESULT: FAILED (one or more trials did not meet requirements)")
    print("=" * 98 + "\n")

    # Representative trial = the one with the median number of samples
    rep_id = sorted(trials.keys(), key=lambda k: trials[k]["stats"]["n_samples"])[
        len(trials) // 2
    ]
    rep = trials[rep_id]

    print(f"Generating plot for representative trial {rep_id} ({rep['path']})...")
    fig, (ax1, ax2) = plt.subplots(2, 1, figsize=(11, 9), sharex=True)

    ax1.plot(rep["t"], rep["torque"], linewidth=0.8, label="Measured Torque")
    ax1.set_title(f"Recorded Torque (Current Proxy) - Trial {rep_id}", fontsize=13)
    ax1.set_ylabel("Torque (Nm)")
    ax1.grid(True, linestyle=":", alpha=0.7)
    ax1.legend(loc="best")

    # Instantaneous frequency over time
    inst_freq = [
        1.0 / (rep["t"][i] - rep["t"][i - 1])
        for i in range(1, len(rep["t"]))
        if rep["t"][i] - rep["t"][i - 1] > 0
    ]
    t_mid = [
        0.5 * (rep["t"][i] + rep["t"][i - 1])
        for i in range(1, len(rep["t"]))
        if rep["t"][i] - rep["t"][i - 1] > 0
    ]
    ax2.plot(t_mid, inst_freq, linewidth=0.6, label="Instantaneous Frequency")
    ax2.axhline(MIN_MEAN_FREQ_HZ, color="r", linestyle="--", linewidth=1,
                label=f"{MIN_MEAN_FREQ_HZ:.0f} Hz requirement")
    ax2.set_title("Instantaneous Sampling Frequency", fontsize=13)
    ax2.set_xlabel("Time (s)")
    ax2.set_ylabel("Frequency (Hz)")
    ax2.grid(True, linestyle=":", alpha=0.7)
    ax2.legend(loc="best")

    plt.tight_layout()
    plt.savefig("sample_rate_verification_plot.png", dpi=300, bbox_inches="tight")
    print("Plot saved as 'sample_rate_verification_plot.png'. "
          "Close the plot window to exit.")
    plt.show()


if __name__ == "__main__":
    main()

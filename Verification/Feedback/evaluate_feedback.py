import csv
import glob
import re
import sys

try:
    import matplotlib.pyplot as plt
except ImportError:
    print("Error: matplotlib is not installed. Run 'pip install matplotlib'.")
    sys.exit(1)


def main():
    file_pattern = re.compile(r"feedback_test_trial_(\d+)\.csv")
    all_csvs = sorted(glob.glob("feedback_test_trial_*.csv"))
    if not all_csvs:
        print("No test data found. Make sure CSV files are in the current directory.")
        sys.exit(1)

    trials = {}
    for file in all_csvs:
        match = file_pattern.search(file)
        if not match:
            continue
        trial_num = int(match.group(1))

        t, target_pos, meas_pos, meas_torque, applied_torque = [], [], [], [], []
        with open(file, "r") as f:
            reader = csv.reader(f)
            try:
                next(reader)
            except StopIteration:
                continue
            for row in reader:
                if len(row) < 6:
                    continue
                try:
                    t.append(float(row[0]))
                    target_pos.append(float(row[1]))
                    meas_pos.append(float(row[2]))
                    meas_torque.append(float(row[4]))
                    applied_torque.append(float(row[5]))
                except ValueError:
                    continue

        trials[trial_num] = {
            "t": t,
            "target_pos": target_pos,
            "meas_pos": meas_pos,
            "meas_torque": meas_torque,
            "applied_torque": applied_torque,
        }

    print("=" * 70)
    print(" REAL-TIME FEEDBACK CONTROL VERIFICATION REPORT")
    print("=" * 70)
    print(f"{'Trial':<8} | {'Samples':<8} | {'Peak |T_meas| (Nm)':<20} | {'Max Pos Err (rad)':<20}")
    print("-" * 70)

    for trial_num in sorted(trials.keys()):
        d = trials[trial_num]
        if not d["t"]:
            continue
        peak_torque = max(abs(v) for v in d["meas_torque"])
        pos_err = [abs(tp - mp) for tp, mp in zip(d["target_pos"], d["meas_pos"])]
        max_err = max(pos_err) if pos_err else 0.0
        print(f"{trial_num:<8} | {len(d['t']):<8} | {peak_torque:<20.5f} | {max_err:<20.5f}")
    print("=" * 70 + "\n")

    print("Generating plots...")
    fig, (ax1, ax2) = plt.subplots(2, 1, figsize=(11, 9))

    for trial_num in sorted(trials.keys()):
        d = trials[trial_num]
        if not d["t"]:
            continue
        label = f"Trial {trial_num}"
        ax1.plot(d["t"], d["meas_torque"], label=f"{label} - Measured", alpha=0.8)
        ax1.plot(d["t"], d["applied_torque"], label=f"{label} - Commanded", linestyle="--", alpha=0.6)
        ax2.plot(d["t"], d["target_pos"], label=f"{label} - Target", linestyle="--", alpha=0.6)
        ax2.plot(d["t"], d["meas_pos"], label=f"{label} - Measured", alpha=0.8)

    ax1.set_title("Measured Torque vs. Commanded Torque During Rotation", fontsize=13)
    ax1.set_xlabel("Time (s)")
    ax1.set_ylabel("Torque (Nm)")
    ax1.grid(True, linestyle=":", alpha=0.7)
    ax1.legend(loc="best", fontsize=9)
    ax1.axhline(0.0, color="black", linewidth=0.5)

    ax2.set_title("Position Tracking During Disturbance", fontsize=13)
    ax2.set_xlabel("Time (s)")
    ax2.set_ylabel("Position (rad)")
    ax2.grid(True, linestyle=":", alpha=0.7)
    ax2.legend(loc="best", fontsize=9)

    plt.tight_layout()
    plt.savefig("feedback_verification_plot.png", dpi=300, bbox_inches="tight")
    print("Plot saved as 'feedback_verification_plot.png'. Close the plot window to exit.")
    plt.show()


if __name__ == "__main__":
    main()

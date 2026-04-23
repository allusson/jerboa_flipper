import csv
import glob
import math
import statistics
import re
import sys
import os

try:
    import matplotlib.pyplot as plt
except ImportError:
    print("Error: matplotlib is not installed. Please run 'pip install matplotlib' to generate the scatter plot.")
    sys.exit(1)

def main():
    # Regex to extract the mass in grams from the filename
    # Matches: torque_test_100g_trial_1.csv -> extracts "100"
    file_pattern = re.compile(r"torque_test_(\d+)g_trial_\d+\.csv")
    
    all_csvs = glob.glob("torque_test_*g_trial_*.csv")
    if not all_csvs:
        print("No test data found. Make sure CSV files are in the current directory.")
        sys.exit(1)

    # Dictionary to group files by mass: { 100: ['file1.csv', 'file2.csv'], ... }
    weight_groups = {}
    for file in all_csvs:
        match = file_pattern.search(file)
        if match:
            mass = int(match.group(1))
            if mass not in weight_groups:
                weight_groups[mass] = []
            weight_groups[mass].append(file)

    # Data structures for plotting
    plot_data = {}

    print("=========================================================================================")
    print(" QUASI-STATIC TORQUE ACCURACY VERIFICATION REPORT")
    print("=========================================================================================")
    print(" Requirement: Calculated torque should be within 0.01 Nm of measured torque.")
    print(" Presented with mean error, standard deviation and 95% confidence interval as a scatter plot.")
    print("-----------------------------------------------------------------------------------------")
    print(f"{'Mass (g)':<10} | {'Trials':<8} | {'Mean MAE (Nm)':<15} | {'Std Dev (Nm)':<12} | {'95% CI (Nm)':<15} | {'Result'}")
    print("-" * 89)

    overall_pass = True
    z_score = 1.96  # For 95% Confidence Interval

    for mass in sorted(weight_groups.keys()):
        files = weight_groups[mass]
        n_trials = len(files)
        
        trial_maes = []
        all_t_est = []
        all_t_ref = []

        # Process each trial for this weight
        for file in files:
            t_est_trial = []
            t_ref_trial = []
            trial_errors = []

            with open(file, 'r') as f:
                reader = csv.reader(f)
                try:
                    next(reader) # Skip header
                except StopIteration:
                    continue
                
                for row in reader:
                    if len(row) < 6:
                        continue
                    try:
                        t_est = float(row[4])
                        t_ref = float(row[5])
                        
                        t_est_trial.append(t_est)
                        t_ref_trial.append(t_ref)
                        trial_errors.append(abs(t_est - t_ref))
                    except ValueError:
                        continue
            
            # Save data for plotting
            all_t_est.extend(t_est_trial)
            all_t_ref.extend(t_ref_trial)

            # Calculate the Mean Absolute Error for this specific trial
            if trial_errors:
                trial_maes.append(sum(trial_errors) / len(trial_errors))

        plot_data[mass] = {'t_est': all_t_est, 't_ref': all_t_ref, 'trial_maes': trial_maes}

        # Calculate statistics across the n trials
        if n_trials == 0 or not trial_maes:
            continue
            
        mean_mae = sum(trial_maes) / len(trial_maes)
        
        if n_trials > 1:
            std_dev = statistics.stdev(trial_maes)
            ci_half_width = z_score * (std_dev / math.sqrt(n_trials))
        else:
            std_dev = 0.0
            ci_half_width = 0.0 # Cannot calculate CI with 1 trial
            
        upper_bound = mean_mae + ci_half_width
        
        # Verification condition: Upper bound of CI on MAE must be < 0.01 Nm
        passed = (upper_bound < 0.01)
        if not passed:
            overall_pass = False
            
        result_str = "PASS" if passed else "FAIL"
        ci_str = f"± {ci_half_width:.5f}" if n_trials > 1 else "N/A (n=1)"

        print(f"{mass:<10} | {n_trials:<8} | {mean_mae:<15.5f} | {std_dev:<12.5f} | {ci_str:<15} | {result_str}")

    print("=========================================================================================")
    if overall_pass:
        print(" FINAL RESULT: PASSED (All weight conditions met the 0.01 Nm accuracy requirement)")
    else:
        print(" FINAL RESULT: FAILED (One or more weight conditions exceeded the 0.01 Nm limit)")
    print("=========================================================================================\n")

    # ==========================================
    # GENERATE SCATTER PLOT 1: Estimated vs Reference Torque
    # ==========================================
    print("Generating estimated vs. reference torque scatter plot...")
    plt.figure(figsize=(10, 8))

    global_min = float('inf')
    global_max = float('-inf')

    for mass, data in plot_data.items():
        t_est = data['t_est']
        t_ref = data['t_ref']

        if not t_est:
            continue

        plt.scatter(t_ref, t_est, alpha=0.5, label=f'{mass}g Load', s=10)

        global_min = min(global_min, min(t_ref), min(t_est))
        global_max = max(global_max, max(t_ref), max(t_est))

    if global_min != float('inf'):
        pad = (global_max - global_min) * 0.05
        line_vals = [global_min - pad, global_max + pad]
        plt.plot(line_vals, line_vals, 'k--', linewidth=2, label='Perfect Agreement (y=x)')

    plt.title('Estimated Torque vs. Reference Torque across Loading Conditions', fontsize=14)
    plt.xlabel('Reference Torque $T_{ref}$ (Nm)', fontsize=12)
    plt.ylabel('Estimated Motor Torque $T_{est}$ (Nm)', fontsize=12)
    plt.legend(loc='best')
    plt.grid(True, linestyle=':', alpha=0.7)
    plt.savefig('torque_verification_plot.png', dpi=300, bbox_inches='tight')
    print("Plot saved as 'torque_verification_plot.png'.")

    # ==========================================
    # GENERATE SCATTER PLOT 2: Mean error, std dev, 95% CI per load
    # ==========================================
    print("Generating mean error scatter plot...")
    plt.figure(figsize=(10, 8))

    masses = []
    mean_errors = []
    std_devs = []
    ci_half_widths = []

    for mass in sorted(plot_data.keys()):
        trial_maes = plot_data[mass]['trial_maes']
        if not trial_maes:
            continue
        n = len(trial_maes)
        mean_err = sum(trial_maes) / n
        if n > 1:
            sd = statistics.stdev(trial_maes)
            ci = z_score * (sd / math.sqrt(n))
        else:
            sd = 0.0
            ci = 0.0
        masses.append(mass)
        mean_errors.append(mean_err)
        std_devs.append(sd)
        ci_half_widths.append(ci)

    # Scatter mean errors with std dev and 95% CI as error bars
    plt.errorbar(masses, mean_errors, yerr=std_devs, fmt='none',
                 ecolor='tab:orange', elinewidth=2, capsize=8,
                 label='Std Dev')
    plt.errorbar(masses, mean_errors, yerr=ci_half_widths, fmt='none',
                 ecolor='tab:blue', elinewidth=2, capsize=14,
                 label='95% Confidence Interval')
    plt.scatter(masses, mean_errors, color='black', zorder=5,
                label='Mean Absolute Error')

    # Requirement limit line
    plt.axhline(y=0.01, color='red', linestyle='--', linewidth=1.5,
                label='0.01 Nm Requirement')

    plt.title('Torque Accuracy: Mean Error with Std Dev and 95% CI per Load', fontsize=14)
    plt.xlabel('Load Mass (g)', fontsize=12)
    plt.ylabel('Absolute Error |$T_{est} - T_{ref}$| (Nm)', fontsize=12)
    plt.legend(loc='best')
    plt.grid(True, linestyle=':', alpha=0.7)

    plt.savefig('torque_error_plot.png', dpi=300, bbox_inches='tight')
    print("Plot saved as 'torque_error_plot.png'. Close the plot windows to exit.")
    plt.show()

if __name__ == "__main__":
    main()
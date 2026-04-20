import csv
import glob
import math
import statistics
import sys
import os
import argparse

def calculate_mae(filepath):
    """Reads a trial CSV and calculates the Mean Absolute Error for the torque."""
    errors = []
    with open(filepath, 'r') as f:
        reader = csv.reader(f)
        
        try:
            header = next(reader) # Skip the header row
        except StopIteration:
            return 0.0
            
        # CSV Format: Time(s),TargetPos(rad),MeasPos(rad),MeasVel(rad/s),MeasTorque(Nm),RefTorque(Nm)
        for row in reader:
            if len(row) < 6:
                continue
            
            try:
                meas_torque = float(row[4])
                ref_torque = float(row[5])
                errors.append(abs(meas_torque - ref_torque))
            except ValueError:
                continue # Skip malformed rows
            
    if not errors:
        return 0.0
        
    return sum(errors) / len(errors)

def main():
    parser = argparse.ArgumentParser(description="Calculate required sample size from pilot CSVs.")
    parser.add_argument("mass_grams", type=int, help="The mass in grams used for the pilot study (e.g., 100)")
    parser.add_argument("--width", type=float, default=0.01, help="Target 95%% CI half-width (default: 0.01 Nm)")
    args = parser.parse_args()

    # Match the filename format from the C++ script: "torque_test_{mass}g_trial_*.csv"
    file_pattern = f"torque_test_{args.mass_grams}g_trial_*.csv"
    csv_files = glob.glob(file_pattern)

    if not csv_files:
        print(f"Error: Could not find any files matching '{file_pattern}' in the current directory.")
        sys.exit(1)

    print(f"Found {len(csv_files)} pilot trial files for {args.mass_grams}g.")
    print("-" * 40)

    mae_values = []
    for file in sorted(csv_files):
        mae = calculate_mae(file)
        mae_values.append(mae)
        print(f" - {os.path.basename(file)}: MAE = {mae:.5f} Nm")

    if len(mae_values) < 2:
        print("\nError: Need at least 2 trials to calculate a standard deviation!")
        sys.exit(1)

    # Calculate statistics
    sigma = statistics.stdev(mae_values)
    z_score = 1.96 # 95% Confidence Interval
    target_width = args.width
    
    # Sample size formula: n = (Z * sigma / W)^2
    n = ((z_score * sigma) / target_width) ** 2
    n_required = math.ceil(n)

    # Print the final report
    print("\n=========================================")
    print(" SAMPLE SIZE CALCULATION REPORT")
    print("=========================================")
    print(f"Pilot Trials Evaluated : {len(mae_values)}")
    print(f"Overall Mean Error     : {statistics.mean(mae_values):.5f} Nm")
    print(f"Standard Dev (sigma)   : {sigma:.5f} Nm")
    print(f"Target CI Half-Width   : {target_width} Nm")
    print("-----------------------------------------")
    print(f"REQUIRED TRIALS (n)    : {n_required} per weight condition")
    print("=========================================")

if __name__ == "__main__":
    main()
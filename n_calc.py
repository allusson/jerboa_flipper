import math
import statistics

def calculate_sample_size(mae_values, target_width=0.01):
    """
    Calculates the required sample size for a 95% Confidence Interval.
    
    :param mae_values: List of Mean Absolute Errors from the pilot study.
    :param target_width: The desired half-width of the confidence interval (0.01 Nm).
    """
    
    # Calculate the sample standard deviation (sigma) of the pilot errors
    sigma = statistics.stdev(mae_values)
    
    # Z-score for a 95% confidence interval
    z_score = 1.96 
    
    # Sample size formula: n = (Z * sigma / W)^2
    n = ((z_score * sigma) / target_width) ** 2
    
    # You cannot run a fraction of a test, so always round up (ceiling)
    n_required = math.ceil(n)
    
    return n_required, sigma

# ==========================================
# ENTER YOUR PILOT DATA HERE
# ==========================================
# Replace these 5 placeholder values with the actual MAE from your 5 pilot trials
pilot_mae_values = [0.213591588, , , , ] 

# Run the calculation
required_trials, calc_sigma = calculate_sample_size(pilot_mae_values)

# Print the report
print("=========================================")
print(" SAMPLE SIZE CALCULATION")
print("=========================================")
print(f"Pilot Trials Run: {len(pilot_mae_values)}")
print(f"Calculated Standard Deviation (sigma): {calc_sigma:.5f} Nm")
print(f"Target CI Half-Width: {0.01} Nm")
print("-----------------------------------------")
print(f"REQUIRED TRIALS (n): {required_trials} per weight condition")
print("=========================================")
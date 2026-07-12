import requests
import matplotlib.pyplot as plt
import pandas as pd

# --- CONFIGURATION ---
LIMIT_ENTRIES = 500  # <-- Adjust this! Lambda will fetch exactly this amount from DynamoDB
API_URL = f"https://jh9wag9l5h.execute-api.eu-north-1.amazonaws.com/data?limit={LIMIT_ENTRIES}"
# ---------------------

def fetch_and_plot():
    try:
        print(f"Requesting the last {LIMIT_ENTRIES} entries from AWS...")
        response = requests.get(API_URL)
        response.raise_for_status()
        data = response.json()
        
        if not data:
            print("No data returned from the table.")
            return

        # Convert to a Pandas DataFrame for easy handling
        df = pd.DataFrame(data)
        
        # Clean data types
        df['timestamp'] = pd.to_datetime(df['timestamp'])
        df['percentage'] = pd.to_numeric(df['percentage'])
        df['voltage'] = pd.to_numeric(df['voltage'])
        
        # Sort chronologically (Lambda gives them to us pre-filtered!)
        df = df.sort_values(by='timestamp')

        # Create the figure layout
        fig, ax1 = plt.subplots(figsize=(10, 5))

        # Plot 1: Battery Percentage (Left Axis - Blue Line)
        color = '#1a5f7a'
        ax1.set_xlabel('Timeline (Date/Time)')
        ax1.set_ylabel('Battery Percentage (%)', color=color, fontweight='bold')
        line1 = ax1.plot(df['timestamp'], df['percentage'], color=color, marker='o', linewidth=2, label='Battery %')
        ax1.tick_params(axis='y', labelcolor=color)
        ax1.set_ylim(0, 105)
        ax1.grid(True, linestyle=':', alpha=0.6)

        # Plot 2: Cell Voltage (Right Axis - Red Dashed Line)
        ax2 = ax1.twinx()  
        color = '#bd2020'
        ax2.set_ylabel('Voltage (V)', color=color, fontweight='bold')
        line2 = ax2.plot(df['timestamp'], df['voltage'], color=color, linestyle='--', marker='x', alpha=0.7, label='Voltage (V)')
        ax2.tick_params(axis='y', labelcolor=color)

        # Formatting titles & layout
        plt.title(f'ESP32-C3 Battery Tracking (Showing {len(df)} Logs)', fontsize=14, fontweight='bold', pad=15)
        fig.autofmt_xdate() # Rotates the dates automatically so they don't overlap
        fig.tight_layout()

        print("Displaying graph window locally...")
        plt.show()

    except Exception as e:
        print(f"An error occurred: {e}")

if __name__ == "__main__":
    fetch_and_plot()
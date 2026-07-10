import os
import json
import pandas as pd
import matplotlib.pyplot as plt

# 1. Dynamically target the file in the script's folder location
script_dir = os.path.dirname(os.path.abspath(__file__))
json_path = os.path.join(script_dir, "zfw7e3fuji3wdgucgpxwf2hdiy.json")

parsed_items = []

# 2. Read the file line-by-line to parse each JSON object independently
try:
    with open(json_path, 'r') as file:
        for line_num, line in enumerate(file, 1):
            line = line.strip()
            if not line:
                continue # Skip empty lines cleanly
                
            try:
                row = json.loads(line)
                item = row["Item"]
                parsed_items.append({
                    "timestamp": item["timestamp"]["S"],
                    "percentage": int(item["percentage"]["N"]),
                    "voltage": float(item["voltage"]["N"])
                })
            except (json.JSONDecodeError, KeyError) as e:
                print(f"[Warning] Skipping invalid format on line {line_num}: {e}")
                
except FileNotFoundError:
    print(f"[Error] Could not find 'battery_data.json' at expected path: {json_path}")
    exit(1)

# 3. Ensure we actually grabbed data points
if not parsed_items:
    print("[Error] No valid data records were extracted from the file.")
    exit(1)

# 4. Load into a Dataframe, typecast, and sort chronologically
df = pd.DataFrame(parsed_items)
df['timestamp'] = pd.to_datetime(df['timestamp'])
df = df.sort_values('timestamp')

# 5. Build and present the line graph
plt.figure(figsize=(10, 5))
plt.plot(df['timestamp'], df['percentage'], marker='o', color='forestgreen', linestyle='-', linewidth=2)

plt.title('ESP32-C3 Battery Charge Cycle History', fontsize=14, fontweight='bold')
plt.xlabel('Time (Date & Hour)', fontsize=11)
plt.ylabel('Battery Capacity (%)', fontsize=11)
plt.ylim(-5, 105) # Keeps scale locked nicely to standard percentage bounds
plt.grid(True, linestyle='--', alpha=0.6)
plt.xticks(rotation=30, ha='right')

plt.tight_layout()
plt.show()
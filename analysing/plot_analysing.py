import pandas as pd
import matplotlib.pyplot as plt

data = pd.read_csv("distribution.csv")

plt.figure(figsize=(12, 6))

plt.scatter(data["Autarkies"], data["Files"], marker="x", s=40)

plt.xscale("symlog", linthresh=10)
# plt.xlim(left=0.5)
plt.xlabel("Number of autarkies")
plt.ylabel("Number of files")
plt.title("Distribution of autarkies")

plt.tight_layout()
plt.savefig("distribution.png", dpi=300)

data_filtered = data[data["Autarkies"] <= 20000]

plt.figure(figsize=(12, 6))

plt.scatter(data_filtered["Autarkies"], data_filtered["Files"], marker="x", s=40)
plt.xscale("symlog", linthresh=10)
plt.xlabel("Number of autarkies")
plt.ylabel("Number of files")
plt.title("Distribution of autarkies (0–20,000)")

plt.tight_layout()
plt.savefig("distribution_zoom.png", dpi=300)

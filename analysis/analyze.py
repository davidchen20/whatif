from pathlib import Path

import matplotlib.pyplot as plt
import pandas as pd

root = Path(__file__).resolve().parents[1]
data = pd.read_csv(root / "statistics.csv")

data["net_financial_position"] = (
    data["total_savings"] - data["total_debt"]
)

fig, ax = plt.subplots()

ax.plot(data["month"], data["total_savings"] / 1e6,
        label="Savings")

ax.plot(data["month"], data["total_debt"] / 1e6,
        label="Debt")

ax.plot(data["month"], data["net_financial_position"] / 1e6,
        label="Savings minus debt")

ax.set_title("Population Financial Position")
ax.set_xlabel("Month")
ax.set_ylabel("Millions of dollars")
ax.legend()
ax.grid(True, alpha=0.3)

# output = root / "analysis" / "savings.png"
# fig.savefig(output, dpi=160, bbox_inches="tight")
# print(f"Saved graph to {output}")

if plt.get_backend().lower() != "agg":
    plt.show()

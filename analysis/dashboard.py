import subprocess

import pandas as pd
import plotly.graph_objects as go
import streamlit as st

from scenarios import DEFAULTS, RUNNER, interval, saved, simulate

st.set_page_config(page_title="WhatIf · Scenario explorer", layout="wide", page_icon="📊")
st.markdown("""<style>
.block-container{padding-top:2.8rem;max-width:1550px}
[data-testid=stSidebar]{background:color-mix(in srgb,#087e79 6%,var(--background-color))}
[data-testid=stMetricValue]{font-size:1.65rem;font-weight:600;letter-spacing:-.04em}
h1,h2,h3{letter-spacing:-.035em}
[data-testid=stSidebar] h2{padding-top:0}
</style>""", unsafe_allow_html=True)

COLORS = ["#087e79", "#c75a29"]
RATES = {"unemployment_rate", "labor_force_participation_rate", "savings_rate", "share_in_debt"}
COUNTS = {"population", "employed", "unemployed", "outside_labor_force", "retired", "students", "age"}
VIEWS = {
    "Overview": ["median_net_worth", "unemployment_rate", "gini_coefficient", "government_debt"],
    "Employment": ["employed", "unemployed", "labor_force_participation_rate", "outside_labor_force", "retired", "unemployment_rate"],
    "Wealth": ["total_savings", "total_debt", "median_net_worth", "share_in_debt", "mean_savings", "median_savings", "mean_debt", "median_debt"],
    "Income": ["mean_income", "median_income", "disposable_income", "savings_rate", "total_consumption", "unexpected_expenses", "total_income", "gini_coefficient"],
    "Government": ["government_debt", "budget_balance", "tax_revenue", "government_expenditure", "ubi_expenditure", "unemployment_expenditure"],
    "Education": ["students", "population"],
    "Person": ["net_worth", "debt", "income", "spending", "savings", "taxes", "transfers", "unexpected_expenses", "debt_payments", "age"],
}


def label(key):
    return key.replace("_", " ").capitalize().replace("Ubi ", "UBI ").replace("Gini coefficient", "Income Gini")


def display(key, x):
    if key in RATES:
        return f"{x:.2%}"
    if key in COUNTS:
        return f"{x:,.1f}" if x % 1 else f"{x:,.0f}"
    if key == "gini_coefficient":
        return f"{x:.3f}"
    for scale, suffix in [(1e9, "B"), (1e6, "M"), (1e3, "K")]:
        if abs(x) >= scale:
            return f"{'-' if x < 0 else ''}${abs(x) / scale:,.2f}{suffix}"
    return f"{'-' if x < 0 else ''}${abs(x):,.2f}"


def plot(frames, key):
    fig = go.Figure()
    for (name, frame), color in zip(frames.items(), COLORS):
        mean, margin = interval(frame, key)
        if margin.notna().any():
            for sign in (1, -1):
                fig.add_scatter(x=mean.index, y=mean + sign * margin, mode="lines",
                                line_width=0, fill="tonexty" if sign < 0 else None,
                                fillcolor=color_to_rgba(color), showlegend=False, hoverinfo="skip")
        fig.add_scatter(x=mean.index, y=mean, name=name, mode="lines" if len(mean) > 1 else "markers",
                        line=dict(color=color, width=2.6),
                        text=[display(key, v) for v in mean],
                        hovertemplate="%{text}<extra>%{fullData.name}</extra>")
    fig.update_layout(height=255, margin=dict(l=4, r=14, t=10, b=4),
                      hovermode="x unified", showlegend=False,
                      xaxis=dict(title="Month", showgrid=False, nticks=7, automargin=True, tickfont_color="#78899b"),
                      yaxis=dict(automargin=True, tickfont_color="#78899b", gridcolor="rgba(110,130,150,.18)", nticks=5,
                                 tickformat=".1%" if key in RATES else ".3f" if key == "gini_coefficient" else "~s",
                                 tickprefix="" if key in RATES | COUNTS | {"gini_coefficient"} else "$"))
    st.plotly_chart(fig, width="stretch", theme=None, config={"displayModeBar": False})


def color_to_rgba(color):
    return "rgba(" + ",".join(str(int(color[i:i+2], 16)) for i in (1, 3, 5)) + ",0.13)"


def run_controls():
    st.subheader("Run a comparison")
    st.caption("Compare the default economy with your settings using matching seeds.")
    population = st.number_input("People", 1, 100000, 10000)
    months = st.number_input("Months", 1, 600, 120)
    seed = st.number_input("Starting seed", 0, 2**32 - 51, 42)
    count = st.number_input("Seed pairs", 1, 50, 1)
    person = st.number_input("Track person ID", 0, population - 1, 0)
    st.markdown("**Alternative policy & economy**")
    tax = st.slider("Income tax (%)", 0, 100, 20)
    ubi = st.number_input("Monthly UBI ($)", 0, 100000, 1000, 100)
    benefit = st.number_input("Unemployment benefit ($)", 0, 100000, 1000, 100)
    loss = st.slider("Monthly job loss (%)", 0., 100., 1., .1)
    retirement = st.number_input("Savings years to retire (0 disables)", 0, 100, 25)
    settings = (tax, ubi, benefit, loss, retirement)
    if not RUNNER.exists():
        st.warning("Build the simulation runner first.")
        st.code("cmake -S . -B build\ncmake --build build --target whatif_dashboard")
    if st.button("Run comparison", type="primary", width="stretch", disabled=not RUNNER.exists()):
        progress = st.progress(0)
        groups = [{}, {}]
        try:
            for index, (name, config) in enumerate([("Baseline", DEFAULTS), ("Alternative", settings)]):
                runs = []
                for i in range(count):
                    progress.progress((index * count + i) / (2 * count), text=f"{name} · seed {seed+i}")
                    runs.append(simulate(population, months, seed+i, person, config))
                for j in range(2):
                    groups[j][name] = pd.concat([pair[j] for pair in runs], ignore_index=True)
            st.session_state.run = (groups, person, seed, count, settings, population, months)
        except (RuntimeError, OSError, subprocess.TimeoutExpired) as error:
            st.error(str(error))
        finally:
            progress.empty()


files = saved()
with st.sidebar:
    st.header("WhatIf")
    source = st.radio("Source", ["Saved results", "New experiment"], index=0 if files else 1)
    if source == "Saved results":
        if not files:
            st.info("Run a new experiment to generate data.")
            st.stop()
        first = st.selectbox("Reference", files, format_func=lambda f: f.name)
        others = [f for f in files if f != first]
        second = st.selectbox("Compare with", [None, *others], index=int(bool(others)),
                              format_func=lambda f: f.name if f else "No comparison")
        frames = {}
        for path in filter(None, [first, second]):
            try:
                data = pd.read_csv(path)
                if "month" not in data or data.empty:
                    raise ValueError("Expected monthly simulation rows")
                frames[path.stem if path.stem != "ubi" else "UBI"] = data
            except (OSError, ValueError) as error:
                st.error(f"{path.name} · {error}")
                st.stop()
        st.caption("Reads results/*.csv and statistics.csv. Run a new experiment for individual histories.")
    else:
        run_controls()

live = source == "New experiment"
st.title("Scenario explorer")
if live:
    if "run" not in st.session_state:
        st.info("Set the experiment parameters in the sidebar and click Run comparison.")
        st.stop()
    groups, person, seed, count, settings, population, months = st.session_state.run
    frames = groups[0]
    tax, ubi, benefit, loss, retirement = settings
    st.caption(f"Last run · {population:,} people · {months} months · {count} seed pair(s) starting at {seed}  "
               f"· Alternative {tax}% tax, ${ubi:,} UBI, ${benefit:,} benefit, {loss:g}% job loss, {retirement} retirement years")
else:
    st.caption("Monthly simulation results · Select New experiment in the sidebar to test a policy.")

views = [v for v in VIEWS if live or v != "Person"]
view = st.segmented_control("View", views, default="Overview", required=True, label_visibility="collapsed")
if view == "Person":
    chosen = st.selectbox(f"Person {person} · select seed", range(seed, seed + count))
    frames = {k: v[v.seed == chosen] for k, v in groups[1].items()}
    st.caption(" · ".join(f"{k} at end of run — age {int(v.iloc[-1].age)}, {v.iloc[-1].employment}" for k, v in frames.items()))
elif live and count > 1:
    st.caption("Lines show seed means. Shading shows pointwise 95% Student t confidence intervals for each mean.")

common = set.intersection(*(set(df.columns) for df in frames.values()))
metrics = [m for m in VIEWS[view] if m in common]
if view == "Overview" and len(metrics) < 4:
    metrics = [m for m in ["total_savings", "total_debt", "employed", "government_debt"] if m in common]
if not metrics:
    st.info("These files lack metrics for this view. Select a newer export.")
    st.stop()
end = min(df.month.max() for df in frames.values())
frames = {k: v[v.month <= end] for k, v in frames.items()}
st.markdown(" ".join(f":{'green' if i == 0 else 'orange'}[●] **{name}**" for i, name in enumerate(frames)) +
            f"  ·  Values at month {end}")
for i, metric in enumerate(metrics):
    if i % 2 == 0:
        cols = st.columns(2)
    with cols[i % 2].container(border=True):
        st.markdown(f"**{label(metric)}**")
        values = [df.loc[df.month == end, metric].mean() for df in frames.values()]
        st.markdown(" ".join(f":{'green' if j == 0 else 'orange'}[**{display(metric, v)}**]" for j, v in enumerate(values)))
        plot(frames, metric)

if len(frames) == 2:
    left, right = frames.values()
    rows = []
    for key in metrics:
        a, b = (df.loc[df.month == end, key].mean() for df in (left, right))
        change = f"{100*(b-a):+.2f} pp" if key in RATES else display(key, b-a)
        rows.append([label(key), display(key, a), display(key, b), change])
    st.subheader(f"Month {end} comparison")
    st.dataframe(pd.DataFrame(rows, columns=["Indicator", *frames, "Change"]), hide_index=True)
    st.caption("Change is the second scenario minus the first. Rate differences use percentage points.")
with st.expander("Monthly data & downloads"):
    for name, df in frames.items():
        st.download_button(f"Download {name}", df.to_csv(index=False), f"{name}-{view}.csv", "text/csv")
        st.dataframe(df, hide_index=True)

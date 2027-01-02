import json
import os
import subprocess
from io import BytesIO
from zipfile import ZIP_DEFLATED, ZipFile

import pandas as pd
import plotly.graph_objects as go
import streamlit as st

from experiment_assistant import ExperimentData, answer_question
from scenarios import DEFAULT_ANNUAL_BIRTH_PROBABILITY, DEFAULTS, RUNNER, group_effects, interval, paired_interval, saved, simulate

st.set_page_config(page_title="WhatIf · Scenario explorer", layout="wide", page_icon="📊")
st.markdown("""<style>
.block-container{padding-top:2.8rem;max-width:1550px}
[data-testid=stSidebar]{background:color-mix(in srgb,#087e79 6%,var(--background-color))}
[data-testid=stMetricValue]{font-size:1.65rem;font-weight:600;letter-spacing:-.04em}
h1,h2,h3{letter-spacing:-.035em}
[data-testid=stSidebar] h2{padding-top:0}
</style>""", unsafe_allow_html=True)

COLORS = ["#087e79", "#c75a29"]
RATES = {"household_essentials_shortfall_rate", "adult_shortfall_after_support_rate",
         "share_negative_net_worth", "adult_essentials_shortfall_rate",
         "unemployment_rate", "labor_force_participation_rate", "savings_rate", "share_in_debt"}
COUNTS = {"departures", "returns_home", "births", "children", "living_newborn_cohort", "deaths", "covered_people", "beneficiaries", "households", "mean_household_size",
          "population", "employed", "unemployed", "outside_labor_force", "retired", "students", "age"}
VIEWS = {
    "Overview": ["median_net_worth", "unemployment_rate", "gini_coefficient", "government_debt"],
    "Households": ["household_essentials_shortfall_rate", "median_household_net_worth",
                   "adult_essentials_shortfall_rate", "adult_shortfall_after_support_rate",
                   "housing_costs_avoided", "support_paid", "joint_savings", "joint_debt",
                   "households", "mean_household_size", "departures", "returns_home"],
    "Employment": ["employed", "unemployed", "labor_force_participation_rate", "outside_labor_force", "retired", "unemployment_rate"],
    "Wealth": ["median_net_worth", "adult_median_net_worth", "share_negative_net_worth",
               "adult_essentials_shortfall_rate", "total_savings", "total_debt", "share_in_debt", "mean_savings", "median_savings", "mean_debt", "median_debt"],
    "Income": ["mean_income", "median_income", "disposable_income", "savings_rate", "total_consumption", "unexpected_expenses", "total_income", "gini_coefficient"],
    "Government": ["government_debt", "budget_balance", "tax_revenue", "government_expenditure", "public_healthcare", "ubi_expenditure", "unemployment_expenditure"],
    "Healthcare": ["covered_people", "public_healthcare", "out_of_pocket_healthcare", "total_healthcare",
                   "medicare_revenue", "healthcare_wage_tax", "healthcare_funding_balance", "budget_balance"],
    "Payroll": ["social_security_revenue", "social_security_expenditure", "social_security_balance",
                "beneficiaries", "medicare_revenue", "employer_payroll", "income_tax_revenue", "tax_revenue"],
    "Education": ["students", "population"],
    "Childcare": ["childcare", "school_expenses", "other_care", "childcare_subsidy"],
    "Births": ["births", "deaths", "population", "children", "living_newborn_cohort", "mean_household_size"],
    "Mortality": ["population", "deaths", "inheritance", "estate_repayments",
                  "debt_written_off", "unclaimed_estates", "estate_asset_sales", "public_care"],
    "Person": ["net_worth", "debt", "income", "spending", "housing_contribution", "net_support", "net_joint_transfer", "savings", "taxes", "employee_payroll_tax", "social_security_benefit", "public_healthcare", "out_of_pocket_healthcare", "healthcare_wage_tax", "transfers", "unexpected_expenses", "debt_payments", "age"],
}


HOUSEHOLD_LABELS = {
    "departures": "Adults moving out this month",
    "returns_home": "Adults returning home this month",
    "children": "Children under 18",
    "living_newborn_cohort": "Living people born during the run",
    "covered_people": "People with public coverage",
    "public_healthcare": "Public healthcare spending",
    "out_of_pocket_healthcare": "Out-of-pocket healthcare",
    "healthcare_wage_tax": "Additional healthcare wage tax",
    "healthcare_funding_balance": "Healthcare funding balance",
    "total_healthcare": "Total healthcare spending",
    "beneficiaries": "Social Security recipients",
    "employer_payroll": "Employer payroll contributions",
    "tax_revenue": "Total tax revenue",
    "household_essentials_shortfall_rate": "Households below essentials",
    "adult_shortfall_after_support_rate": "Adults below essentials after support",
    "housing_costs_avoided": "Monthly housing costs avoided",
    "support_paid": "Monthly support between people",
    "mean_household_size": "People per household",
    "net_support": "Support received minus support paid",
    "net_joint_transfer": "Net transfers from joint accounts",
}


def label(key):
    if key in HOUSEHOLD_LABELS:
        return HOUSEHOLD_LABELS[key]
    if key == "share_negative_net_worth":
        return "People with negative net worth"
    if key == "adult_essentials_shortfall_rate":
        return "Adults with income below essentials"
    if key == "median_net_worth":
        return "Median net worth (all ages)"
    return key.replace("_", " ").capitalize().replace("Ubi ", "UBI ").replace("Gini coefficient", "Income Gini")


def display(key, x):
    if key in RATES:
        return f"{x:.2%}"
    if key == "mean_household_size":
        return f"{x:,.2f}"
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
    st.plotly_chart(fig, key=f"plot-{key}", width="stretch", theme=None, config={"displayModeBar": False})


def color_to_rgba(color):
    return "rgba(" + ",".join(str(int(color[i:i+2], 16)) for i in (1, 3, 5)) + ",0.13)"


def healthcare_controls(name):
    modes = ["Off", "Medicare-style", "Universal"]
    mode = st.selectbox(f"{name} coverage", modes)
    age = 65
    share = levy = 0
    if mode != "Off":
        if mode == "Medicare-style":
            age = st.number_input(f"{name} eligibility age", 0, 100, 65)
        share = st.slider(f"{name} public share (%)", 0, 100, 80 if mode == "Medicare-style" else 100)
        levy = st.number_input(f"{name} extra wage tax (%)", 0., 100., 0., .1)
    return modes.index(mode), age, share / 100, levy / 100


def care_summary(settings):
    mode, age, share, levy = settings
    if mode == 0:
        return "Off"
    eligible = f"Ages {age}+" if mode == 1 else "Universal"
    return f"{eligible}, {share:.0%} public share, {levy:.2%} extra wage tax"


def run_controls():
    st.subheader("Run a comparison")
    st.caption("Compare the default economy with your settings using matching seeds.")
    households = st.toggle("Model households", value=True,
                           help="Both scenarios share the same starting families, bills and joint accounts. "
                                "Turn off to use the original individual model.")
    mortality = st.toggle("Model mortality", value=False,
                          help="Use the same age-based death draws in both runs. Uses the SSA 2023 "
                               "period table with equal weighting by sex.")
    births = households and st.toggle("Model births", value=False,
                                      help="Both scenarios use one monthly draw per household with "
                                           "an adult aged 18–44. Each successful draw adds one child.")
    childcare = households and st.toggle("Model childcare", value=False,
                                         help="Include age-specific care and school expenses and childcare "
                                              "subsidies in both scenarios.")
    moves = households and st.toggle("Model independent living", value=False,
                                     help="Adults can leave a parent's home when they can afford to live alone "
                                          "and return after three consecutive months of shortfalls.")
    move_out, student_multiplier, return_chance = .02, .5, .5
    if moves:
        move_out = st.number_input("Monthly move-out probability (%)", 0., 100., 2., .1) / 100
        student_multiplier = st.number_input("Enrolled student move-out multiplier", 0., 1., .5, .05)
        return_chance = st.number_input("Monthly return probability after three short months (%)",
                                        0., 100., 50., 1.) / 100
    monthly_arrivals, emigration_probability = 0, 0.0
    if st.toggle("Model migration", value=False):
        monthly_arrivals = st.number_input("People arriving each month", min_value=0, value=0)
        emigration_probability = st.number_input("Monthly departure probability per household or individual (%)",
                                                0., 100., 0., .1) / 100
    birth_probability = DEFAULT_ANNUAL_BIRTH_PROBABILITY
    if births:
        birth_probability = st.number_input("Annual birth probability per eligible household (%)",
                                            0., 100., birth_probability * 100, .1,
                                            help="A household-level proxy. A value of 100% makes every "
                                                 "eligible monthly draw succeed.") / 100
    population = st.number_input("People", 1, 100000, 10000)
    months = st.number_input("Months", 1, 600, 120)
    seed = st.number_input("Starting seed", 0, 2**32 - 51, 42)
    count = st.number_input("Seed pairs", 1, 50, 1)
    person = st.number_input("Track person ID", 0, population - 1, 0,
                             help="Choose someone in the starting population. Children born during "
                                  "a run are included in population statistics.")
    st.markdown("**Alternative policy & economy**")
    tax_mode = st.selectbox("Income tax model", [
        "Flat in both", "US federal 2026 in alternative", "US federal 2026 in both"])
    payroll_mode = st.selectbox("Payroll taxes & Social Security",
                                ["Off", "Alternative only", "Both scenarios"])
    if payroll_mode != "Off":
        st.caption("Includes employer contributions, estimated prior earnings and retirement benefits "
                   "from age 67. Choose healthcare coverage separately below.")
    tax = st.slider("Alternative flat income tax (%)", 0, 100, 20, disabled=tax_mode != "Flat in both")
    if tax_mode != "Flat in both":
        st.caption("Federal brackets and standard deductions. Spouses file jointly in household mode. "
                   "Unemployment benefits are taxable. UBI is exempt. No income tax credits.")
    ubi = st.number_input("Monthly UBI ($)", 0, 100000, 1000, 100)
    benefit = st.number_input("Unemployment benefit ($)", 0, 100000, 1000, 100)
    loss = st.slider("Monthly job loss (%)", 0., 100., 1., .1)
    retirement = st.number_input("Savings years to retire (0 disables)", 0, 100, 25)
    with st.expander("Healthcare coverage", expanded=True):
        st.caption("Choose who qualifies and how much the government pays. The optional tax applies "
                   "to wages on top of existing taxes. Remaining costs use the general budget.")
        care = (healthcare_controls("Baseline"), healthcare_controls("Alternative"))
        if care[0] != care[1] and ubi:
            st.caption("The alternative also includes UBI. Set UBI to $0 to isolate healthcare.")
    settings = (tax, ubi, benefit, loss, retirement)
    if not RUNNER.exists():
        st.warning("Build the simulation runner first.")
        st.code("cmake -S . -B build\ncmake --build build --target whatif_dashboard")
    if st.button("Run comparison", type="primary", width="stretch", disabled=not RUNNER.exists()):
        progress = st.progress(0)
        groups = [{}, {}, {}]
        try:
            bundle = BytesIO()
            with ZipFile(bundle, "w", compression=ZIP_DEFLATED) as archive:
                for index, (name, config) in enumerate([("Baseline", DEFAULTS), ("Alternative", settings)]):
                    runs = []
                    for i in range(count):
                        progress.progress((index * count + i) / (2 * count), text=f"{name} · seed {seed+i}")
                        progressive = tax_mode == "US federal 2026 in both" or (
                            index == 1 and tax_mode == "US federal 2026 in alternative")
                        payroll = payroll_mode == "Both scenarios" or (index == 1 and payroll_mode == "Alternative only")
                        runs.append(simulate(population, months, seed+i, person, config,
                                             households=households, progressive=progressive, payroll=payroll,
                                             healthcare=care[index], archive=archive, label=name, mortality=mortality,
                                             births=births, annual_birth_probability=birth_probability,
                                             childcare=childcare, independent_living=moves,
                                             move_out_probability=move_out, student_multiplier=student_multiplier,
                                             return_probability=return_chance, monthly_arrivals=monthly_arrivals,
                                             emigration_probability=emigration_probability, include_snapshot=True))
                    for j in range(3):
                        groups[j][name] = pd.concat([pair[j] for pair in runs], ignore_index=True)
            st.session_state.pop("experiment_answer", None)
            st.session_state.bundle = bundle.getvalue()
            st.session_state.run = (groups, person, seed, count, settings, population, months, tax_mode,
                                    payroll_mode, care, mortality, birth_probability if births else None, childcare, moves)
        except (RuntimeError, OSError, ValueError, subprocess.TimeoutExpired) as error:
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
        preferred = next((i for i, f in enumerate(files) if f.stem == "household_baseline"), 0)
        first = st.selectbox("Reference", files, index=preferred, format_func=lambda f: f.name)
        others = [f for f in files if f != first]
        partner = {"baseline": "ubi", "ubi": "baseline", "household_baseline": "household_ubi",
                   "household_ubi": "household_baseline", "medicare": "universal_healthcare",
                   "universal_healthcare": "medicare"}.get(first.stem)
        default = next((i for i, f in enumerate(others, 1) if f.stem == partner), 0)
        second = st.selectbox("Compare with", [None, *others], index=default,
                              format_func=lambda f: f.name if f else "No comparison")
        frames = {}
        saved_sources = {}
        for path in filter(None, [first, second]):
            try:
                data = pd.read_csv(path)
                if "month" not in data or data.empty:
                    raise ValueError("Expected monthly simulation rows")
                name = {"ubi": "UBI", "household_baseline": "Household baseline",
                        "household_ubi": "Household UBI", "medicare": "Medicare-style",
                        "universal_healthcare": "Universal + 3% wage tax"}.get(path.stem, path.stem)
                frames[name] = data
                saved_sources[name] = path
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
    (groups, person, seed, count, settings, population, months, tax_mode, payroll_mode,
     care, mortality, birth_probability, childcare, moves) = st.session_state.run
    frames = groups[0]
    tax, ubi, benefit, loss, retirement = settings
    tax_summary = f"Flat tax 20% vs {tax}%" if tax_mode == "Flat in both" else tax_mode
    st.caption(f"Last run · {population:,} people · {months} months · {count} seed pair(s) starting at {seed}  "
               f"· {tax_summary} · Payroll {payroll_mode} · Alternative ${ubi:,} UBI, ${benefit:,} benefit, {loss:g}% job loss, {retirement} retirement years")
    st.caption(f"Healthcare · Baseline {care_summary(care[0])} · Alternative {care_summary(care[1])}")
    birth_summary = "Off" if birth_probability is None else f"{birth_probability:.2%} annually per eligible household"
    st.caption(f"Mortality {'On' if mortality else 'Off'} · Births {birth_summary} "
               f"· Childcare {'On' if childcare else 'Off'} · Independent living {'On' if moves else 'Off'}")
else:
    st.caption("Monthly simulation results · Select New experiment in the sidebar to test a policy.")

with st.expander("Ask this experiment"):
    gemini_key = os.getenv("GEMINI_API_KEY")
    provider = "Gemini" if gemini_key else "OpenAI"
    api_key = gemini_key or os.getenv("OPENAI_API_KEY")
    if not api_key:
        st.info("Set GEMINI_API_KEY or OPENAI_API_KEY on the dashboard server to enable questions.")
    else:
        scope = ("live",) if live else tuple(
            (path.name, path.stat().st_mtime_ns) for path in saved_sources.values()
        )
        previous = st.session_state.get("experiment_answer")
        if previous and previous[0] != scope:
            st.session_state.pop("experiment_answer")
        st.caption(f"Questions, scenario settings, and queried monthly summaries are sent to {provider}.")
        with st.form("experiment_question"):
            question = st.text_input("Question", max_chars=1000,
                                     placeholder="How did household affordability change over time?")
            submitted = st.form_submit_button("Ask")
        if submitted and question.strip():
            st.session_state.pop("experiment_answer", None)
            try:
                from openai import APIError, OpenAI
            except ImportError:
                st.error("Install analysis/requirements.txt to enable the assistant.")
            else:
                metadata = {"availability": "Saved CSV exports have no verified run settings."}
                if live:
                    with ZipFile(BytesIO(st.session_state.bundle)) as archive:
                        metadata = {}
                        for name in frames:
                            with archive.open(f"{name}-{seed}/experiment.json") as manifest:
                                metadata[name] = json.load(manifest)
                    metadata["seed_count"] = count
                    sources = {name: f"{name}-{{seed}}/statistics.csv in the experiment download"
                               for name in frames}
                else:
                    sources = {name: path.name for name, path in saved_sources.items()}
                metric_keys = {key for view, keys in VIEWS.items() if view != "Person" for key in keys}
                metrics = {key: {"label": label(key), "unit": (
                    "fraction" if key in RATES else "index" if key == "gini_coefficient"
                    else "count" if key in COUNTS else "USD"
                )} for key in sorted(metric_keys)}
                experiment = ExperimentData(frames, sources, metadata, live, metrics,
                                            snapshots=groups[2] if live else None)
                try:
                    options = {"api_key": api_key, "max_retries": 0}
                    if gemini_key:
                        options["base_url"] = "https://generativelanguage.googleapis.com/v1beta/openai/"
                    default_model = "gemini-3.5-flash-lite" if gemini_key else "gpt-5.4-mini"
                    model = os.getenv("WHATIF_GEMINI_MODEL" if gemini_key else "WHATIF_ASSISTANT_MODEL",
                                      default_model)
                    with st.spinner("Querying experiment results…"), OpenAI(**options) as client:
                        answer, evidence = answer_question(
                            client, model, question.strip(), experiment, gemini=bool(gemini_key)
                        )
                    st.session_state.experiment_answer = (scope, question.strip(), answer, evidence)
                except APIError:
                    st.error(f"The request to {provider} failed. Check the API key, model access, quota, and connectivity.")
                except RuntimeError as error:
                    st.error(str(error))
        if previous := st.session_state.get("experiment_answer"):
            _, asked, answer, evidence = previous
            st.text(asked)
            st.text(answer)
            for name, result in evidence:
                st.markdown(f"**[{result['evidence_id']}] {result.get('label', 'Experiment settings and metrics')}**")
                if name == "catalog":
                    st.json(result, expanded=False)
                else:
                    st.caption(f"{result['unit']} · " + " · ".join(
                        f"{scenario}: {path}" for scenario, path in result["sources"].items()
                    ))
                    if "definition" in result:
                        st.caption(result["definition"])
                    st.dataframe(pd.DataFrame(result["rows"]), hide_index=True)

modes = {"households" in df for df in frames.values()}
if len(modes) > 1:
    st.warning("Only one export includes households. Starting wealth and living costs may differ. "
               "Select two household exports to compare household metrics.")
elif True in modes:
    st.caption("Household model · Joint balances are split equally among adults in population wealth metrics.")
elif live:
    st.caption("Individual model · Enable Model households and rerun for shared finances.")

views = [v for v in VIEWS if (live or v != "Person") and (v != "Households" or modes == {True})]
if not all("childcare" in df for df in frames.values()):
    views.remove("Childcare")
if not all("births" in df for df in frames.values()):
    views.remove("Births")
if not all("estate_repayments" in df for df in frames.values()):
    views.remove("Mortality")
if not all("social_security_revenue" in df for df in frames.values()) or (live and payroll_mode == "Off"):
    views.remove("Payroll")
if not all("public_healthcare" in df for df in frames.values()):
    views.remove("Healthcare")
view = st.segmented_control("View", views, default="Overview", required=True, label_visibility="collapsed")
if view == "Person":
    chosen = st.selectbox(f"Person {person} · select seed", range(seed, seed + count))
    frames = {k: v[v.seed == chosen] for k, v in groups[1].items()}
    st.caption(" · ".join(f"{k} at month {int(v.iloc[-1].month)} — age {int(v.iloc[-1].age)}, {v.iloc[-1].employment}" for k, v in frames.items()))
elif live and count > 1:
    st.caption("Lines show seed means. Shading shows pointwise 95% Student t confidence intervals for each mean.")

common = set.intersection(*(set(df.columns) for df in frames.values()))
metrics = [m for m in VIEWS[view] if m in common]
if view == "Overview" and len(metrics) < 4:
    metrics = [m for m in ["total_savings", "total_debt", "employed", "government_debt"] if m in common]
if view == "Childcare":
    st.caption("Monthly totals cover all children. Childcare is shown before subsidies. "
               "The government pays the subsidy toward that bill. Prices are illustrative.")
if view == "Births":
    st.caption("Births and deaths are monthly counts. Population includes everyone alive at month end. "
               "Children born during a run enter household expenses in their birth month.")
if view == "Mortality":
    st.caption("Deaths and estate amounts are monthly. Unclaimed estates go to the treasury. "
               "Public care covers dependent shortfalls when no adult remains in a household.")
if view == "Healthcare":
    st.caption("Public payments cover routine care and medical shocks. The funding balance equals Medicare "
               "payroll revenue plus the extra wage tax minus public payments. All values are monthly. "
               "Age-based coverage is a simplified model. Prices and care use are synthetic.")
if view == "Payroll":
    st.caption("Monthly revenue includes employees and employers. Employer payroll is already included "
               "in Social Security and Medicare revenue. Social Security balance subtracts modeled "
               "retirement benefits only. See Healthcare for medical spending.")
if view == "Person":
    st.caption("Out-of-pocket healthcare is the patient's cost after coverage, before household sharing.")
if view == "Person" and payroll_mode == "Off":
    metrics = [m for m in metrics if m not in {"employee_payroll_tax", "social_security_benefit"}]
if view == "Households":
    st.caption("A household falls short when combined after-tax income cannot cover housing, utilities, "
               "food, transportation, healthcare and net dependent expenses. Each household counts once. Net worth includes joint balances.")
    st.caption("The two adult rates compare assigned essentials with income before and after net support. "
               "They exclude joint withdrawals and loans. Housing costs avoided compare actual charges with "
               "separate housing for each adult at their current living standard.")
if view == "Person" and "net_support" in common:
    st.caption("Personal net worth excludes joint accounts. Positive transfers are money received. "
               "Joint transfers include withdrawals and borrowing, less deposits.")
if view == "Wealth":
    if "adult_median_net_worth" in common:
        st.caption("Adults are 18+. Negative net worth covers all ages. Essentials include housing, utilities, food, "
                   "transportation, healthcare and net dependent expenses. Income includes transfers and excludes taxes.")
    else:
        st.info("Select newer exports or run a new experiment to see the adult and hardship indicators.")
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
        def format_change(value):
            return f"{100 * value:+.2f} pp" if key in RATES else display(key, value)

        row = [label(key), display(key, a), display(key, b)]
        if live:
            mean, margin = paired_interval(left[left.month == end], right[right.month == end], key)
            row.extend([format_change(mean), "—" if pd.isna(margin) else
                        f"{format_change(mean - margin)} to {format_change(mean + margin)}"])
        else:
            row.append(format_change(b - a))
        rows.append(row)
    comparison = ["Mean paired change", "95% CI"] if live else ["Change"]
    st.subheader(f"Month {end} comparison")
    st.dataframe(pd.DataFrame(rows, columns=["Indicator", *frames, *comparison]), hide_index=True)
    if live:
        st.caption("The 95% Student t interval uses differences within matching seeds and requires at least two pairs.")
    st.caption("Change is the second scenario minus the first. Rate differences use percentage points.")
with st.expander("Monthly data & downloads"):
    if live:
        st.download_button("Download complete experiment", st.session_state.bundle,
                           f"whatif-{seed}-{count}-pairs.zip", "application/zip")
        st.caption("Includes both scenarios, all seeds, person histories, population snapshots and settings. "
                   "Unzip and run ./build/whatif --replay PATH_TO_FOLDER to check the results.")
    for name, df in frames.items():
        st.download_button(f"Download {name}", df.to_csv(index=False), f"{name}-{view}.csv", "text/csv")
        st.dataframe(df, hide_index=True)

if live:
    st.subheader("Who is better off?")
    st.caption("Adults grouped by employment at the start. Changes compare personal net worth at the end "
               "of the alternative and baseline. Personal net worth excludes shared household balances.")
    try:
        effects = group_effects(groups[2]["Baseline"], groups[2]["Alternative"])
        def effect_interval(value, margin, percentage=False):
            if pd.isna(value):
                return "—"
            def fmt(number):
                return f"{number:.1%}" if percentage else f"${number:,.0f}"
            if pd.isna(margin):
                return fmt(value)
            return f"{fmt(value)} ({fmt(value - margin)} to {fmt(value + margin)})"

        table = []
        for row in effects.itertuples():
            table.append([row.group, row.matched, row.excluded, row.seeds,
                          effect_interval(row.better, row.better_margin, True),
                          effect_interval(row.similar, row.similar_margin, True),
                          effect_interval(row.worse, row.worse_margin, True),
                          effect_interval(row.change, row.change_margin)])
        st.dataframe(pd.DataFrame(table, columns=["Starting group", "People compared", "Not compared",
                     "Seeds", "Better off", "Within $100", "Worse off", "Mean change"]),
                     hide_index=True)
        st.caption("Better or worse means a change greater than $100 in either direction. Each seed has equal "
                   "weight. Parentheses show 95% intervals across seeds when at least two contain the group. "
                   "Not compared means the person died or emigrated in at least one scenario. "
                   "New arrivals and people outside these three starting groups are excluded.")
    except (ValueError, KeyError) as error:
        st.warning(f"Group comparison unavailable: {error}")


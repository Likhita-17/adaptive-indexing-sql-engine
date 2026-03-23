import json
import os
import subprocess
import time
from typing import Any, Dict, List

import pandas as pd
import streamlit as st


# ---------------- Backend Engine ----------------

BASE_DIR = os.path.dirname(os.path.abspath(__file__))


def ensure_engine_built() -> str:
    """Return path to engine.exe, building it first if necessary."""
    exe_path = os.path.join(BASE_DIR, "build", "engine.exe")

    if os.path.exists(exe_path):
        return exe_path

    st.info("engine.exe not found — building with CMake...")

    # Configure
    result = subprocess.run(
        ["cmake", "-B", "build", "-G", "MinGW Makefiles"],
        cwd=BASE_DIR,
        capture_output=True,
        text=True,
    )
    if result.returncode != 0:
        st.error(f"CMake configure failed:\n{result.stderr}")
        st.stop()

    # Build
    result = subprocess.run(
        ["cmake", "--build", "build"],
        cwd=BASE_DIR,
        capture_output=True,
        text=True,
    )
    if result.returncode != 0:
        st.error(f"CMake build failed:\n{result.stderr}")
        st.stop()

    if not os.path.exists(exe_path):
        st.error("Build succeeded but engine.exe not found.")
        st.stop()

    st.success("Engine built successfully!")
    return exe_path


def spawn_engine():
    exe_path = ensure_engine_built()

    env = os.environ.copy()
    env["PATH"] = r"C:\msys64\mingw64\bin;" + env["PATH"]

    process = subprocess.Popen(
        [exe_path],
        stdin=subprocess.PIPE,
        stdout=subprocess.PIPE,
        stderr=subprocess.DEVNULL,
        text=True,
        bufsize=1,
        cwd=os.path.join(BASE_DIR, "build"),
        env=env,
        creationflags=subprocess.CREATE_NO_WINDOW,
    )
    print("ENGINE STARTED — PID:", process.pid)
    return process


def get_engine():
    if "engine_process" not in st.session_state:
        st.session_state.engine_process = spawn_engine()

    engine = st.session_state.engine_process

    if engine.poll() is not None:
        print("ENGINE DIED (exit code:", engine.returncode, ") — restarting")
        st.warning("Backend engine crashed. Restarting...")
        st.session_state.engine_process = spawn_engine()
        engine = st.session_state.engine_process

    return engine


def run_backend_query_raw(query: str) -> Dict[str, Any]:
    engine = get_engine()

    if engine.poll() is not None:
        st.error("Backend engine not running")
        return {}

    try:
        start = time.perf_counter()

        engine.stdin.write(query + "\n")
        engine.stdin.flush()

        while True:
            line = engine.stdout.readline()
            if line == "":
                st.error("Backend engine terminated unexpectedly")
                return {}

            line = line.strip()
            if not line.startswith("{"):
                continue

            elapsed_ms = (time.perf_counter() - start) * 1000
            payload = json.loads(line)
            payload["elapsed_ms"] = round(elapsed_ms, 2)
            return payload

    except Exception as e:
        st.error(f"Backend communication error: {e}")
        return {}


# ---------------- Session State ----------------

def init_session_state():
    if "query_log" not in st.session_state:
        st.session_state["query_log"] = []

    if "history" not in st.session_state:
        st.session_state["history"] = {
            "query_id": [],
            "query_count": [],
            "index_build_count": [],
            "used_index": [],
            "scan": [],
            "thrash": [],
        }

    if "last_result" not in st.session_state:
        st.session_state["last_result"] = None


# ---------------- Metrics ----------------

def record_metrics(payload: Dict[str, Any]):
    hist = st.session_state["history"]
    next_id = len(hist["query_id"]) + 1

    used_index = bool(payload.get("used_index", False))
    thrash = bool(payload.get("thrashing_detected", False))
    scan = not used_index

    hist["query_id"].append(next_id)
    hist["query_count"].append(int(payload.get("query_count", 0)))
    hist["index_build_count"].append(int(payload.get("index_build_count", 0)))
    hist["used_index"].append(1 if used_index else 0)
    hist["scan"].append(1 if scan else 0)
    hist["thrash"].append(1 if thrash else 0)

    st.session_state["last_result"] = payload


# ---------------- UI Components ----------------

def payload_to_dataframe(payload: Dict[str, Any]) -> pd.DataFrame | None:
    """Convert a backend payload to a pandas DataFrame, or None if empty."""
    rows: List = payload.get("rows", [])
    columns: List[str] = payload.get("columns", [])

    if not rows:
        return None

    if columns:
        return pd.DataFrame(rows, columns=columns)
    return pd.DataFrame(rows)


def render_query_result_table(payload: Dict[str, Any]):
    df = payload_to_dataframe(payload)

    if df is None:
        st.info("No rows returned")
        return

    st.subheader("Query Result")
    st.dataframe(df, use_container_width=True)


def render_index_status(payload: Dict[str, Any]):
    used_index = bool(payload.get("used_index", False))
    thrashing = bool(payload.get("thrashing_detected", False))

    if thrashing:
        color = "#ff4b4b"
        text = "Thrashing detected — indexing disabled"
    elif used_index:
        color = "#4caf50"
        text = "Index used"
    else:
        color = "#ffcc00"
        text = "Full scan"

    st.markdown(
        f'<div style="padding:12px;border-radius:6px;background:{color};font-weight:bold;">'
        f"{text}</div>",
        unsafe_allow_html=True,
    )


def render_metrics_panel(payload: Dict[str, Any]):
    col1, col2, col3 = st.columns(3)
    col1.metric("Total Queries", payload.get("query_count", 0))
    col2.metric("Index Builds", payload.get("index_build_count", 0))
    col3.metric(
        "Indexing Enabled",
        "Yes" if payload.get("indexing_enabled", False) else "No",
    )


def render_charts():
    hist = st.session_state["history"]

    if not hist["query_id"]:
        st.info("Run queries to generate analytics.")
        return

    df_line = pd.DataFrame(
        {
            "query_id": hist["query_id"],
            "query_count": hist["query_count"],
            "index_build_count": hist["index_build_count"],
        }
    ).set_index("query_id")

    st.subheader("Query Count vs Index Builds")
    st.line_chart(df_line)

    usage_counts = {
        "Index used": sum(hist["used_index"]),
        "Scan": sum(hist["scan"]),
        "Thrashing events": sum(hist["thrash"]),
    }

    df_bar = pd.DataFrame(
        {"mode": list(usage_counts.keys()), "count": list(usage_counts.values())}
    ).set_index("mode")

    st.subheader("Index Usage Frequency")
    st.bar_chart(df_bar)


# ---------------- Workload Simulation ----------------

def run_workload_simulation():
    st.info("Running workload simulation...")

    patterns = [
        "SELECT * FROM employees WHERE age = 25",
        "SELECT * FROM employees WHERE age = 30",
        "SELECT * FROM employees WHERE age = 25",
        "SELECT * FROM employees WHERE department = Engineering",
    ]

    for q in patterns:
        payload = run_backend_query_raw(q)
        if payload:
            record_metrics(payload)
        time.sleep(0.05)


# ---------------- Main UI ----------------

def main():
    st.set_page_config(
        page_title="Adaptive Indexing Mini SQL Engine", layout="wide"
    )

    init_session_state()

    st.title("Adaptive Indexing Mini SQL Engine")

    # ---------- SQL Terminal ----------
    st.subheader("SQL Terminal")

    sql_input = st.text_area(
        "Enter SQL commands",
        height=220,
        placeholder=(
            "CREATE TABLE employees (id int, age int, department string)\n"
            "INSERT INTO employees VALUES (1,25,Engineering)\n"
            "INSERT INTO employees VALUES (2,30,Sales)\n"
            "INSERT INTO employees VALUES (3,25,HR)\n"
            "SELECT * FROM employees WHERE age = 25\n"
            "UPDATE employees SET age = 40 WHERE id = 2\n"
            "DELETE FROM employees WHERE age = 25"
        ),
    )

    run_sql = st.button("Run SQL", key="run_sql")

    if run_sql:
        queries = [line.strip() for line in sql_input.split("\n") if line.strip()]

        for q in queries:
            payload = run_backend_query_raw(q)

            if payload:
                record_metrics(payload)

                st.session_state["query_log"].append(
                    {"query": q, "result": payload}
                )

    # ---------- Latest Result ----------
    last = st.session_state.get("last_result")

    if last:
        left, right = st.columns([1, 1])

        with left:
            render_query_result_table(last)
            elapsed = last.get("elapsed_ms")
            if elapsed is not None:
                st.caption(f"Query executed in {elapsed} ms")

        with right:
            st.subheader("Index Status")
            render_index_status(last)
            render_metrics_panel(last)

    st.divider()

    # ---------- Query History ----------
    st.subheader("Query History")

    if st.session_state["query_log"]:
        if st.button("Clear Query History", key="clear_history"):
            st.session_state["query_log"] = []
            st.rerun()

        for item in st.session_state["query_log"]:
            st.code(item["query"], language="sql")
            payload = item["result"]
            df = payload_to_dataframe(payload)
            if df is not None:
                st.dataframe(df, use_container_width=True)
            else:
                st.info("No rows returned")
            elapsed = payload.get("elapsed_ms")
            if elapsed is not None:
                st.caption(f"Executed in {elapsed} ms")
    else:
        st.info("No queries executed yet.")

    st.divider()

    # ---------- Workload Simulation ----------
    st.subheader("Workload Simulation")

    if st.button("Run Workload Simulation", key="run_workload"):
        run_workload_simulation()

    st.divider()

    render_charts()


if __name__ == "__main__":
    main()
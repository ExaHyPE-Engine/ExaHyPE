# This file is part of the ExaHyPE2 project. For conditions of distribution and
# use, please see the copyright notice at www.peano-framework.org
"""Runs the cases of the test scripts. A case that hangs fails after an hour with its stacks."""

import os
import shutil
import signal
import subprocess
import sys

from pathlib import Path

TIME_LIMIT = 3600
DEBUGGER_TIME_LIMIT = 300


def run_case(command, cwd, env):
    """Runs a command. Raises a subprocess error when it fails or runs too long."""
    process = subprocess.Popen(command, cwd=cwd, env=env)
    try:
        code = process.wait(timeout=TIME_LIMIT)
    except subprocess.TimeoutExpired:
        processes = process_tree(process.pid)
        print(
            f"The case runs longer than {TIME_LIMIT // 60} minutes. Its processes:",
            flush=True,
        )
        for pid, name in processes:
            print(f"  {pid} {name}", flush=True)
        for pid, name in processes:
            print(f"--- Stacks of process {pid} ({name})", flush=True)
            print_stacks(pid)
        end_processes(process, processes)
        raise
    if code != 0:
        raise subprocess.CalledProcessError(code, command)


def process_tree(root):
    """Returns the ID and name of a process and of all its descendants."""
    if sys.platform == "win32":
        query = (
            "Get-CimInstance Win32_Process | ForEach-Object "
            '{ "$($_.ProcessId) $($_.ParentProcessId) $($_.Name)" }'
        )
        listing = run_tool(["powershell", "-NoProfile", "-Command", query])
    elif sys.platform == "darwin":
        listing = run_tool(["ps", "-A", "-o", "pid=", "-o", "ppid=", "-o", "comm="])
    else:
        listing = linux_process_listing()
    parents = {}
    names = {}
    for line in listing.decode(errors="replace").splitlines():
        fields = line.split(None, 2)
        if len(fields) == 3 and fields[0].isdigit() and fields[1].isdigit():
            parents[int(fields[0])] = int(fields[1])
            names[int(fields[0])] = fields[2].strip()
    tree = [root]
    for pid in tree:
        tree += [
            child for child, parent in parents.items() if parent == pid and child != pid
        ]
    return [(pid, names.get(pid, "?")) for pid in tree]


def linux_process_listing():
    """Lists the ID, parent ID and name of every process."""
    lines = []
    for entry in Path("/proc").iterdir():
        if entry.name.isdigit():
            try:
                stat = (entry / "stat").read_text(encoding="utf-8", errors="replace")
            except OSError:
                continue
            name = stat[stat.find("(") + 1 : stat.rfind(")")]
            parent = stat[stat.rfind(")") + 2 :].split()[1]
            lines.append(f"{entry.name} {parent} {name}")
    return "\n".join(lines).encode()


def print_stacks(pid):
    """Prints the stacks of all threads of a process."""
    if sys.platform == "win32":
        cdb = shutil.which("cdb") or str(
            Path(os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)"))
            / "Windows Kits/10/Debuggers/x64/cdb.exe"
        )
        command = [cdb, "-pv", "-p", str(pid), "-c", "~*k; q"]
    elif sys.platform == "darwin":
        command = ["lldb", "--batch", "-p", str(pid), "-o", "thread backtrace all"]
    else:
        command = ["gdb", "--batch", "-p", str(pid), "-ex", "thread apply all bt"]
    sys.stdout.buffer.write(run_tool(command))
    sys.stdout.flush()


def run_tool(command):
    """Returns the output of a tool, or why the tool could not run."""
    try:
        return subprocess.run(
            command,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            timeout=DEBUGGER_TIME_LIMIT,
            check=False,
        ).stdout
    except (OSError, subprocess.TimeoutExpired) as error:
        return f"{command[0]}: {error}\n".encode()


def end_processes(process, processes):
    """Ends a process and all its descendants."""
    if sys.platform == "win32":
        run_tool(["taskkill", "/F", "/T", "/PID", str(process.pid)])
    else:
        for pid, _ in reversed(processes):
            try:
                os.kill(pid, signal.SIGKILL)
            except OSError:
                pass
    process.wait()

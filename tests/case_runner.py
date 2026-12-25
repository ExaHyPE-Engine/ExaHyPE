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
        processes = case_processes(process.pid, cwd)
        print(
            f"The case runs longer than {TIME_LIMIT // 60} minutes. Its processes:",
            flush=True,
        )
        for pid, name in processes:
            print(f"  {pid} {name}", flush=True)
        for pid, name in processes:
            print(f"--- Stacks of process {pid} ({name})", flush=True)
            print_stacks(pid)
        end_processes(processes)
        process.wait()
        raise
    if code != 0:
        raise subprocess.CalledProcessError(code, command)


def case_processes(root, folder):
    """Returns the ID and name of a process, of every process that runs an executable
    of the case folder and of their descendants."""
    listing = process_listing()
    folder = Path(folder).resolve()
    parents = {pid: parent for pid, parent, _, _ in listing}
    names = {pid: name for pid, _, name, _ in listing}
    case = [root] + [
        pid
        for pid, _, _, executable in listing
        if pid != root
        and Path(executable).is_absolute()
        and Path(executable).resolve().is_relative_to(folder)
    ]
    for pid in case:
        case += [
            child
            for child, parent in parents.items()
            if parent == pid and child not in case
        ]
    return [(pid, names.get(pid, "?")) for pid in case]


def process_listing():
    """Returns the ID, parent ID, name and executable of every process."""
    if sys.platform == "win32":
        query = (
            "Get-CimInstance Win32_Process | ForEach-Object "
            '{ "$($_.ProcessId)`t$($_.ParentProcessId)`t$($_.Name)`t$($_.ExecutablePath)" }'
        )
        output = run_tool(["powershell", "-NoProfile", "-Command", query])
        lines = [
            line.split("\t") for line in output.decode(errors="replace").splitlines()
        ]
    elif sys.platform == "darwin":
        output = run_tool(["ps", "-A", "-o", "pid=", "-o", "ppid=", "-o", "comm="])
        lines = []
        for line in output.decode(errors="replace").splitlines():
            pid, parent, command = (line.split(None, 2) + ["", "", ""])[:3]
            lines.append([pid, parent, command, command])
    else:
        lines = linux_process_listing()
    return [
        (int(fields[0]), int(fields[1]), fields[2].strip(), fields[3].strip())
        for fields in lines
        if len(fields) == 4
        and fields[0].strip().isdigit()
        and fields[1].strip().isdigit()
    ]


def linux_process_listing():
    """Returns the ID, parent ID, name and executable of every process."""
    lines = []
    for entry in Path("/proc").iterdir():
        if entry.name.isdigit():
            try:
                stat = (entry / "stat").read_text(encoding="utf-8", errors="replace")
            except OSError:
                continue
            try:
                executable = os.readlink(entry / "exe")
            except OSError:
                executable = ""
            name = stat[stat.find("(") + 1 : stat.rfind(")")]
            parent = stat[stat.rfind(")") + 2 :].split()[1]
            lines.append([entry.name, parent, name, executable])
    return lines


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


def end_processes(processes):
    """Ends every process of a case."""
    for pid, _ in reversed(processes):
        if sys.platform == "win32":
            run_tool(["taskkill", "/F", "/T", "/PID", str(pid)])
        else:
            try:
                os.kill(pid, signal.SIGKILL)
            except OSError:
                pass

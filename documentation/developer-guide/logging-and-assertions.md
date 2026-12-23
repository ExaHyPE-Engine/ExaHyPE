# Logging and Assertions

Use the technical architecture `tarch` to log, to assert and to stop a run, whatever layer you work in.
You find the headers in `tarch/instrumentation` and `tarch`. For the wording of a
message, see [Text Conventions](text-conventions.md#messages). For the unit tests, see
[Unit Tests](unit-tests.md).

## Build Modes

The build mode sets two preprocessor switches:

| Mode | `EXAHYPE_ASSERTIONS` | `EXAHYPE_DEBUG` | Effect |
|---|---|---|---|
| `Release` | 0 | 0 | Assertions and debug messages compile to empty statements |
| `Asserts` | 1 | 0 | Assertions run |
| `Debug` | 1 | 1 | Assertions run, and debug messages compile in |

Information, warnings and errors appear in every mode.

## Log Messages

```cpp
#include "tarch/instrumentation/Info.h"
#include "tarch/instrumentation/Warning.h"

LOG_INFO("Refined the grid to " << numberOfCells << " cells");
LOG_WARNING("Detected a message that rank " << partner << " still has to send");
```

| Macro | Header | Output |
|---|---|---|
| `LOG_INFO` | `tarch/instrumentation/Info.h` | Standard output of the global master |
| `LOG_WARNING` | `tarch/instrumentation/Warning.h` | Standard error of every rank, yellow on a terminal |
| `LOG_ERROR` | `tarch/instrumentation/Error.h` | Standard error of every rank, bold red on a terminal; the run continues |
| `LOG_DEBUG` | `tarch/instrumentation/Debug.h` | Standard output of the global master in `Debug` builds |

Pass a stream expression to the macro. It adds the scope for you: The namespace, the class and the
function you call it from.

`tarch::instrumentation::Log` formats every line once and passes it to two sinks:
`tarch::instrumentation::CommandLineSink` for the terminal and `tarch::instrumentation::FileSink`
for a file. You only get colours on an interactive terminal, never in files or redirected output.

## Assertions

Check a condition with `ASSERTION(expression, values...)` from `tarch/Assertions.h`. If it is false, the
run stops and prints the file, the line, the expression and every further argument with its value.

```cpp
ASSERTION(index >= 0 and index < size, index, size);
```

## Termination and Non-Critical Assertions

Stop a run with `tarch::terminateWithError(message)` from `tarch/Termination.h`. It stops all ranks and
prints the message together with the function that called it. For the cases in which you assert or
stop, see [C++ Conventions](cpp-conventions.md#failures-and-assertions).

Use a non-critical assertion when the application should still write its state before it stops.
Call `tarch::triggerNonCriticalAssertion(requirement, values)` from `tarch/NonCriticalAssertions.h`.
After a violation, every rank stops, and the run returns a non-zero exit code. A run with snapshots
(`-ns` above 0) writes a final snapshot first.

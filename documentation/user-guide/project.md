# The Project

## Options of a Script

Read the options of your script with `exahype2.ArgumentParser`. It works like
`argparse.ArgumentParser` and adds the options of every project, such as `--build-mode` and
`--dimensions`:

```python
def parse_arguments():
    parser = exahype2.ArgumentParser()
    parser.add_argument("-dofs", "--degrees-of-freedom", type=int, default=4)
    return parser.parse_args()
```

Your projects take their options from this parse. Pass `--help` to list all options.
Your script adds zero options of its own? Leave the parser out, and the project reads the command line itself.

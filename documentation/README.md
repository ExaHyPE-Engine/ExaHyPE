# Documentation

Edit the pages of the ExaHyPE documentation in this folder.

Install the tools once from the root of the checkout. For the C++ Reference,
also install [Doxygen](https://www.doxygen.nl) 1.10 or newer.

```bash
python3 -m venv venv
source venv/bin/activate
pip install -r requirements.txt
```

Build the site with one command:

```bash
python3 documentation/build.py
```

Open `documentation/_build/html/index.html` to see the result.
A page that consists only of its title without further content stays out of the site.
Add text to the page to make it visible.

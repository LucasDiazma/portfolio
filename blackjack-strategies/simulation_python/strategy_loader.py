import json
import os

HERE = os.path.dirname(os.path.abspath(__file__))
NOTEBOOK = os.path.join(HERE, 'strategies.ipynb')


def load_notebook(path=NOTEBOOK):
    with open(path, encoding='utf-8') as f:
        nb = json.load(f)
    ns = {'__name__': 'bj_strategies', '__file__': path}
    for cell in nb['cells']:
        if cell['cell_type'] == 'code' and 'export' in cell.get('metadata', {}).get('tags', []):
            exec(compile(''.join(cell['source']), '<strategies.ipynb>', 'exec'), ns)
    return ns


NS = load_notebook()

#!/usr/bin/env python3
"""Rewrites the one Custom Function of a venue shader graph from a GLSL source file.

    python3 Tools/Venues/graph_function.py                # every graph in Tools/Venues/graphs/
    python3 Tools/Venues/graph_function.py GravityLens    # one of them

Assets/ShaderGraphs/Venue/<Name>.shadergraph's Custom Function body is Tools/Venues/graphs/<Name>.glsl.
The source's leading comment lines declare the graph's properties, in order:

    //@ Float Cross 0 0 1            a Float property: its default, then its range
    //@ Vec3 Up 0 1 0                a Vec3 property: its default
    //@ Color Deep 0.05 0.04 0.2     a Vec3 property shown as a colour

Properties the graph has and the source doesn't declare are left as they are (and stay inputs of
the function, in the graph's order, before the declared ones that are new). The graph's other
nodes (UV, Time, Position) are untouched. Afterwards regenerate the graph's .sg/ sources and
compile them (Tools/Venues/build_graphs.sh).

A source that starts with

    //@ Graph PostProcess BeforeTonemap

is the whole of its graph: a post-process pass whose one Custom Function takes the declared
properties and the screen UV and gives Color. The graph is written from scratch each time (made
if it isn't there), so a property the source drops is gone from the graph too.

    //@ Graph Unlit

is the same for a surface that is nothing but its own light (a sky dome): opaque, both faces, no
shadows, no fog. Its function takes the declared properties, the mesh's UV and Seconds.
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
SOURCES = os.path.join(HERE, 'graphs')
GRAPHS = os.path.join(ROOT, 'Assets', 'ShaderGraphs', 'Venue')


def whole(name, source, target, injection):
    """The graph of a post-process pass, or of an unlit surface, that is nothing but its Custom Function."""
    surface = target == 'Unlit'
    settings = {'Target': 'Unlit', 'Surface': 'Opaque', 'RenderFace': 'Both', 'CastShadows': False, 'Fog': False} if surface else \
        {'Target': target, 'Surface': 'Transparent', 'Injection': injection}
    graph = {'Version': 1, 'Settings': settings, 'Properties': [], 'Nodes': [], 'Links': []}
    graph['Nodes'].append({'Id': 1, 'Type': 'Output', 'Position': [0, 0], 'Settings': {}})
    inputs = []
    for i, prop in enumerate(declared(source)):
        prop = dict(Id=f'p{i + 1}', **prop)
        graph['Properties'].append(prop)
        graph['Nodes'].append({'Id': i + 2, 'Type': 'Property', 'Position': [-900, -300 + 90 * i], 'Settings': {'Property': prop['Id']}})
        graph['Links'].append([i + 2, 'Out', 100, prop['Name']])
        inputs.append({'Name': prop['Name'], 'Type': prop['Type']})
    uv = len(inputs) + 2
    graph['Nodes'].append({'Id': uv, 'Type': 'UV', 'Position': [-900, -300 + 90 * len(inputs)], 'Settings': {}})
    graph['Links'].append([uv, 'Out', 100, 'UV'])
    inputs.append({'Name': 'UV', 'Type': 'Vec2'})
    if surface:
        graph['Nodes'].append({'Id': uv + 1, 'Type': 'Time', 'Position': [-900, -300 + 90 * len(inputs)], 'Settings': {}})
        graph['Links'].append([uv + 1, 'Time', 100, 'Seconds'])
        inputs.append({'Name': 'Seconds', 'Type': 'Float'})
    graph['Links'].append([100, 'Color', 1, 'Color'])
    body = '\n'.join(line for line in source.splitlines() if not line.startswith('//@')).strip('\n')
    graph['Nodes'].append({'Id': 100, 'Type': 'CustomFunction', 'Position': [-450, 0], 'Settings': {
        'Name': name, 'Inputs': inputs, 'Outputs': [{'Name': 'Color', 'Type': 'Vec3'}], 'Code': body}})
    with open(os.path.join(GRAPHS, name + '.shadergraph'), 'w') as f:
        f.write(json.dumps(graph, indent='\t') + '\n')
    print(f'{name}: written whole, {len(graph["Properties"])} properties, {len(body.splitlines())} lines')


def declared(source):
    out = []
    for line in source.splitlines():
        if not line.startswith('//@'):
            continue
        kind, name, *values = line[3:].split()
        if kind == 'Graph':
            continue
        values = [float(v) for v in values]
        if kind == 'Float':
            default, limits = values[0], values[1:3] or [0.0, 1.0]
            out.append({'Name': name, 'Type': 'Float', 'Exposed': True, 'Default': [default] * 4, 'Range': limits})
        elif kind in ('Vec3', 'Color'):
            prop = {'Name': name, 'Type': 'Vec3', 'Exposed': True, 'Default': (values + [0.0, 0.0, 0.0])[:3] + [1.0 if kind == 'Color' else 0.0]}
            if kind == 'Color':
                prop['IsColor'] = True
            out.append(prop)
        else:
            raise SystemExit(f'{name}: unknown property type {kind}')
    return out


def rewrite(name):
    with open(os.path.join(SOURCES, name + '.glsl')) as f:
        source = f.read()
    first = source.splitlines()[0].split()
    if first[:2] == ['//@', 'Graph']:
        return whole(name, source, first[2], first[3] if len(first) > 3 else '')
    path = os.path.join(GRAPHS, name + '.shadergraph')
    with open(path) as f:
        raw = f.read()
    graph = json.loads(raw)
    function = next(n for n in graph['Nodes'] if n['Type'] == 'CustomFunction')
    properties = {p['Name']: p for p in graph['Properties']}
    node_of = {n['Settings']['Property']: n for n in graph['Nodes'] if n['Type'] == 'Property'}
    inputs = function['Settings']['Inputs']
    for prop in declared(source):
        had = properties.get(prop['Name'])
        if had:
            had.update(prop)
            continue
        prop = dict(Id=f'p{len(graph["Properties"]) + 1}', **prop)
        graph['Properties'].append(prop)
        properties[prop['Name']] = prop
        taken = [n['Id'] for n in graph['Nodes'] if n['Id'] < function['Id']]
        low = min(n['Position'][1] for n in graph['Nodes'] if n['Type'] == 'Property')
        node = {'Id': max(taken) + 1, 'Type': 'Property', 'Position': [-1200, low + 90 * len(node_of)], 'Settings': {'Property': prop['Id']}}
        graph['Nodes'].insert(graph['Nodes'].index(function), node)
        node_of[prop['Id']] = node
        # The new input goes after the last property input, before the graph's own (UV, Time...).
        last = max((i for i, inp in enumerate(inputs) if inp['Name'] in properties and inp['Name'] != prop['Name']), default=-1)
        inputs.insert(last + 1, {'Name': prop['Name'], 'Type': prop['Type']})
        graph['Links'].insert(len(graph['Links']) - 1, [node['Id'], 'Out', function['Id'], prop['Name']])
    body = '\n'.join(line for line in source.splitlines() if not line.startswith('//@')).strip('\n')
    function['Settings']['Code'] = body
    with open(path, 'w') as f:
        f.write(json.dumps(graph, indent='\t') + ('\n' if raw.endswith('\n') else ''))
    print(f'{name}: {len(graph["Properties"])} properties, {len(body.splitlines())} lines')


def main():
    names = sys.argv[1:] or sorted(f[:-5] for f in os.listdir(SOURCES) if f.endswith('.glsl'))
    for name in names:
        rewrite(name)


if __name__ == '__main__':
    main()

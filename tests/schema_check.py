"""NEXUSWAVE-NODE-IP-MPX - a small checker for the part of JSON Schema that the contract of the server uses.

Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.

Supports $ref inside the document, type, required, properties, additionalProperties false, items, pattern, minimum, maximum and
maxLength. A keyword it does not know raises an error, so a change of the contract cannot slip through unchecked.
"""
import re

KNOWN = {"type", "required", "properties", "additionalProperties", "items", "pattern", "minimum", "maximum", "maxLength",
         "description", "$ref"}


def _resolve(document, ref):
    node = document
    for part in ref[2:].split("/"):
        node = node[part]
    return node


def _type_ok(kind, value):
    if kind == "object":
        return isinstance(value, dict)
    if kind == "array":
        return isinstance(value, list)
    if kind == "string":
        return isinstance(value, str)
    if kind == "boolean":
        return isinstance(value, bool)
    if kind == "integer":
        return isinstance(value, int) and not isinstance(value, bool)
    if kind == "number":
        return isinstance(value, (int, float)) and not isinstance(value, bool)
    raise ValueError(f"unknown type {kind}")


def errors(document, schema, value, path="$"):
    """The list of reasons why value does not follow schema (empty when it does)."""
    if "$ref" in schema:
        return errors(document, _resolve(document, schema["$ref"]), value, path)
    unknown = set(schema) - KNOWN
    if unknown:
        raise ValueError(f"{path}: the checker does not know {sorted(unknown)}")
    found = []
    if "type" in schema and not _type_ok(schema["type"], value):
        return [f"{path}: expected {schema['type']}"]
    if isinstance(value, dict):
        for name in schema.get("required", []):
            if name not in value:
                found.append(f"{path}: missing {name}")
        properties = schema.get("properties", {})
        for name, item in value.items():
            if name in properties:
                found += errors(document, properties[name], item, f"{path}.{name}")
            elif schema.get("additionalProperties", True) is False:
                found.append(f"{path}: unexpected {name}")
    if isinstance(value, list) and "items" in schema:
        for index, item in enumerate(value):
            found += errors(document, schema["items"], item, f"{path}[{index}]")
    if isinstance(value, str):
        if "pattern" in schema and re.search(schema["pattern"], value) is None:
            found.append(f"{path}: does not match {schema['pattern']}")
        if "maxLength" in schema and len(value) > schema["maxLength"]:
            found.append(f"{path}: longer than {schema['maxLength']}")
    if isinstance(value, (int, float)) and not isinstance(value, bool):
        if "minimum" in schema and value < schema["minimum"]:
            found.append(f"{path}: below {schema['minimum']}")
        if "maximum" in schema and value > schema["maximum"]:
            found.append(f"{path}: above {schema['maximum']}")
    return found

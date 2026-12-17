"""Emit evidence only after the driver's corresponding checks succeed."""
import json

PREFIX = "INDE-GTK-CHECKPOINT "


def checkpoint(*cases):
    print(PREFIX + json.dumps(cases), flush=True)

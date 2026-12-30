"""Curated non-text visual cues for selected civic landmarks.

Use ``OBJECTS`` to look up an OpenStreetMap UID returned by
``atlas.monuments.greens.read``.  The geometry remains in the greens index;
this module adds concise, source-checked appearance notes only.
"""

from .cues import OBJECTS, SOURCES, STREET_FURNITURE

__all__ = ["OBJECTS", "SOURCES", "STREET_FURNITURE"]

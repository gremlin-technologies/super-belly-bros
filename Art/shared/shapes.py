"""Small helpers for building models. Lengths are in centimeters."""
import numpy as np


def vec(*values):
    return np.array(values, float)


def linear(code):
    """A color like #ffe9cc as the amounts of light Unreal works with."""
    values = np.array([int(code[i : i + 2], 16) for i in (1, 3, 5)]) / 255.0
    return np.where(values <= 0.04045, values / 12.92, ((values + 0.055) / 1.055) ** 2.4)

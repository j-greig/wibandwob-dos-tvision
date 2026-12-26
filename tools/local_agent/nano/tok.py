"""Word tokenizer shared by the generator, the trainer and the runtime. Keeps case (titles and big words are
copied as typed); splits punctuation and quote marks into their own tokens."""
import re

_RX = re.compile(r"[A-Za-z_$]+|[0-9]+|[^\sA-Za-z0-9_$]")


def tokenize(s: str) -> list[str]:
    return _RX.findall(s)


def shape(t: str) -> int:
    """What a word looks like: number, ALL CAPS, Capitalised, a quote mark, another mark, or 0."""
    if t.isdigit():
        return 1
    if t.isupper() and len(t) > 1:
        return 2
    if t[:1].isupper():
        return 3
    if t in ("'", '"'):
        return 4
    if not t[:1].isalnum():
        return 5
    return 0

"""Word tokenizer shared by the generator, the trainer and the runtime. Keeps case (titles and big words are
copied as typed); splits punctuation and quote marks into their own tokens."""
import re

_RX = re.compile(r"[A-Za-z_$]+|[0-9]+|[^\sA-Za-z0-9_$]")


def tokenize(s: str) -> list[str]:
    return _RX.findall(s)

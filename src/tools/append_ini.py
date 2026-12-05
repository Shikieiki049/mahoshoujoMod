"""Append mod ini sections to a vanilla language ini (UTF-8, CRLF), replacing earlier copies of the same sections."""
import sys, re
dst, src = sys.argv[1], sys.argv[2]
base = open(dst, "rb").read().decode("utf-8")
add = open(src, "rb").read().decode("utf-8").replace("\r\n", "\n").strip("\n")
mod_sections = set(re.findall(r"^\[([^\]]+)\]", add, re.M))
# drop any existing section with the same name (idempotent re-patching)
out, skip = [], False
for line in base.replace("\r\n", "\n").split("\n"):
    m = re.match(r"^\[([^\]]+)\]", line)
    if m: skip = m.group(1) in mod_sections
    if not skip: out.append(line)
text = "\n".join(out).rstrip("\n") + "\n" + add + "\n"
open(dst, "wb").write(text.replace("\n", "\r\n").encode("utf-8"))

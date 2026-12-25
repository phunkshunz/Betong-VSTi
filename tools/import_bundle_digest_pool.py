#!/usr/bin/env python3
"""Import only the existing authorized digest-only MASKINHALLEN bundle array.
Never accepts a plaintext key list or emits individual hashes to stdout.
Pinned public reference: Fasvakt-VSTi 8bdc877a5c1b3ff006e5c4992d5c1e81940a6d25 src/LicensPool.h.
"""
import argparse, hashlib, pathlib, re
EXPECTED = "ea53ca94918f95cd2e50805b867b5097f2790eb406e9d1ebc874bb91a0e34e9d"
COUNT, WIDTH = 3000, 10
def verified_bundle(text):
    if not re.search(r"\bkHashBytes\s*=\s*10\s*;", text) or not re.search(r"\bkBundleN\s*=\s*3000\s*;", text):
        raise ValueError("canonical count/width absent")
    match=re.search(r"\bkBundle\[\]\s*=\s*\{([\s\S]*?)\};",text)
    if not match or re.sub(r"0x[0-9a-fA-F]{2}\b|[\s,]", "", match.group(1)):
        raise ValueError("invalid digest-only array syntax")
    data=bytes(int(x,16) for x in re.findall(r"0x([0-9A-Fa-f]{2})\b",match.group(1)))
    if len(data)!=COUNT*WIDTH:raise ValueError("incorrect bundle length")
    entries=[data[i:i+WIDTH] for i in range(0,len(data),WIDTH)]
    distinct=sorted(set(entries))
    if len(distinct)!=COUNT or hashlib.sha256(b"".join(distinct)).hexdigest()!=EXPECTED:
        raise ValueError("canonical aggregate mismatch, refusing output")
    return data
def main():
    parser=argparse.ArgumentParser()
    parser.add_argument("canonical_header",type=pathlib.Path)
    parser.add_argument("output",type=pathlib.Path)
    args=parser.parse_args()
    if args.canonical_header.is_symlink() or args.canonical_header.name!="LicensPool.h":
        parser.error("supply the pinned existing digest-only LicensPool.h")
    try:data=verified_bundle(args.canonical_header.read_text(encoding="utf-8"))
    except (OSError,ValueError) as e:parser.error(str(e))
    rows=["    "+", ".join(f"0x{x:02x}" for x in data[i:i+WIDTH])+"," for i in range(0,len(data),WIDTH)]
    body="#pragma once\n#include <cstddef>\n#include <cstdint>\nnamespace betong::bundle {\ninline constexpr std::size_t kBundleCount = 3000;\ninline constexpr std::uint8_t kBundleDigests[] = {\n"+"\n".join(rows)+"\n};\n}\n"
    try:
        with args.output.open("x", encoding="utf-8") as file:file.write(body)
    except OSError as e:parser.error(str(e))
    print("verified canonical bundle pool: count=3000 width=10 aggregate="+EXPECTED)
if __name__=="__main__":main()

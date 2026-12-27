"""SH-2 disassembler with the syntax of the GNU assembler."""


class Insn:
    __slots__ = ("text", "kind", "target", "size", "reg", "delayed")

    def __init__(self, text, kind="", target=None, size=0, reg=None, delayed=False):
        self.text = text
        # branch (bra), cond (bt, bf), call (bsr), calls (jsr, bsrf), jump (jmp, braf), ret (rts, rte), load (PC
        # relative), mova, or empty for everything else
        self.kind = kind
        self.target = target
        self.size = size
        self.reg = reg
        self.delayed = delayed


def s8(value):
    return value - 0x100 if value & 0x80 else value


def s12(value):
    return value - 0x1000 if value & 0x800 else value


# Two registers, by the first and the last four bits
TWO = {
    (0x0, 0x4): "mov.b r{m},@(r0,r{n})", (0x0, 0x5): "mov.w r{m},@(r0,r{n})", (0x0, 0x6): "mov.l r{m},@(r0,r{n})",
    (0x0, 0x7): "mul.l r{m},r{n}", (0x0, 0xC): "mov.b @(r0,r{m}),r{n}", (0x0, 0xD): "mov.w @(r0,r{m}),r{n}",
    (0x0, 0xE): "mov.l @(r0,r{m}),r{n}", (0x0, 0xF): "mac.l @r{m}+,@r{n}+",
    (0x2, 0x0): "mov.b r{m},@r{n}", (0x2, 0x1): "mov.w r{m},@r{n}", (0x2, 0x2): "mov.l r{m},@r{n}",
    (0x2, 0x4): "mov.b r{m},@-r{n}", (0x2, 0x5): "mov.w r{m},@-r{n}", (0x2, 0x6): "mov.l r{m},@-r{n}",
    (0x2, 0x7): "div0s r{m},r{n}", (0x2, 0x8): "tst r{m},r{n}", (0x2, 0x9): "and r{m},r{n}",
    (0x2, 0xA): "xor r{m},r{n}", (0x2, 0xB): "or r{m},r{n}", (0x2, 0xC): "cmp/str r{m},r{n}",
    (0x2, 0xD): "xtrct r{m},r{n}", (0x2, 0xE): "mulu.w r{m},r{n}", (0x2, 0xF): "muls.w r{m},r{n}",
    (0x3, 0x0): "cmp/eq r{m},r{n}", (0x3, 0x2): "cmp/hs r{m},r{n}", (0x3, 0x3): "cmp/ge r{m},r{n}",
    (0x3, 0x4): "div1 r{m},r{n}", (0x3, 0x5): "dmulu.l r{m},r{n}", (0x3, 0x6): "cmp/hi r{m},r{n}",
    (0x3, 0x7): "cmp/gt r{m},r{n}", (0x3, 0x8): "sub r{m},r{n}", (0x3, 0xA): "subc r{m},r{n}",
    (0x3, 0xB): "subv r{m},r{n}", (0x3, 0xC): "add r{m},r{n}", (0x3, 0xD): "dmuls.l r{m},r{n}",
    (0x3, 0xE): "addc r{m},r{n}", (0x3, 0xF): "addv r{m},r{n}",
    (0x4, 0xF): "mac.w @r{m}+,@r{n}+",
    (0x6, 0x0): "mov.b @r{m},r{n}", (0x6, 0x1): "mov.w @r{m},r{n}", (0x6, 0x2): "mov.l @r{m},r{n}",
    (0x6, 0x3): "mov r{m},r{n}", (0x6, 0x4): "mov.b @r{m}+,r{n}", (0x6, 0x5): "mov.w @r{m}+,r{n}",
    (0x6, 0x6): "mov.l @r{m}+,r{n}", (0x6, 0x7): "not r{m},r{n}", (0x6, 0x8): "swap.b r{m},r{n}",
    (0x6, 0x9): "swap.w r{m},r{n}", (0x6, 0xA): "negc r{m},r{n}", (0x6, 0xB): "neg r{m},r{n}",
    (0x6, 0xC): "extu.b r{m},r{n}", (0x6, 0xD): "extu.w r{m},r{n}", (0x6, 0xE): "exts.b r{m},r{n}",
    (0x6, 0xF): "exts.w r{m},r{n}",
}

# One register, by the first four and the last eight bits
ONE = {
    (0x0, 0x02): "stc sr,r{n}", (0x0, 0x12): "stc gbr,r{n}", (0x0, 0x22): "stc vbr,r{n}",
    (0x0, 0x29): "movt r{n}", (0x0, 0x0A): "sts mach,r{n}", (0x0, 0x1A): "sts macl,r{n}", (0x0, 0x2A): "sts pr,r{n}",
    (0x4, 0x00): "shll r{n}", (0x4, 0x10): "dt r{n}", (0x4, 0x20): "shal r{n}",
    (0x4, 0x01): "shlr r{n}", (0x4, 0x11): "cmp/pz r{n}", (0x4, 0x21): "shar r{n}",
    (0x4, 0x02): "sts.l mach,@-r{n}", (0x4, 0x12): "sts.l macl,@-r{n}", (0x4, 0x22): "sts.l pr,@-r{n}",
    (0x4, 0x03): "stc.l sr,@-r{n}", (0x4, 0x13): "stc.l gbr,@-r{n}", (0x4, 0x23): "stc.l vbr,@-r{n}",
    (0x4, 0x04): "rotl r{n}", (0x4, 0x24): "rotcl r{n}", (0x4, 0x05): "rotr r{n}", (0x4, 0x15): "cmp/pl r{n}",
    (0x4, 0x25): "rotcr r{n}",
    (0x4, 0x06): "lds.l @r{n}+,mach", (0x4, 0x16): "lds.l @r{n}+,macl", (0x4, 0x26): "lds.l @r{n}+,pr",
    (0x4, 0x07): "ldc.l @r{n}+,sr", (0x4, 0x17): "ldc.l @r{n}+,gbr", (0x4, 0x27): "ldc.l @r{n}+,vbr",
    (0x4, 0x08): "shll2 r{n}", (0x4, 0x18): "shll8 r{n}", (0x4, 0x28): "shll16 r{n}",
    (0x4, 0x09): "shlr2 r{n}", (0x4, 0x19): "shlr8 r{n}", (0x4, 0x29): "shlr16 r{n}",
    (0x4, 0x0A): "lds r{n},mach", (0x4, 0x1A): "lds r{n},macl", (0x4, 0x2A): "lds r{n},pr",
    (0x4, 0x1B): "tas.b @r{n}",
    (0x4, 0x0E): "ldc r{n},sr", (0x4, 0x1E): "ldc r{n},gbr", (0x4, 0x2E): "ldc r{n},vbr",
}

NONE = {0x0008: "clrt", 0x0018: "sett", 0x0028: "clrmac", 0x0009: "nop", 0x0019: "div0u", 0x001B: "sleep"}

GBR = {0xC0: ("mov.b r0,@({d},gbr)", 1), 0xC1: ("mov.w r0,@({d},gbr)", 2), 0xC2: ("mov.l r0,@({d},gbr)", 4),
       0xC4: ("mov.b @({d},gbr),r0", 1), 0xC5: ("mov.w @({d},gbr),r0", 2), 0xC6: ("mov.l @({d},gbr),r0", 4)}

IMM = {0xC8: "tst #{i},r0", 0xC9: "and #{i},r0", 0xCA: "xor #{i},r0", 0xCB: "or #{i},r0",
       0xCC: "tst.b #{i},@(r0,gbr)", 0xCD: "and.b #{i},@(r0,gbr)", 0xCE: "xor.b #{i},@(r0,gbr)",
       0xCF: "or.b #{i},@(r0,gbr)"}


def decode(word, pc):
    """Returns None if the word is not an SH-2 instruction."""
    top, n, m, low = word >> 12, (word >> 8) & 15, (word >> 4) & 15, word & 15
    byte = word & 0xFF
    if word in NONE:
        return Insn(NONE[word])
    if word == 0x000B:
        return Insn("rts", "ret", delayed=True)
    if word == 0x002B:
        return Insn("rte", "ret", delayed=True)
    if top in (0x0, 0x4) and (top, byte) in ONE:
        return Insn(ONE[top, byte].format(n=n))
    if top == 0x0 and byte == 0x03:
        return Insn(f"bsrf r{n}", "calls", reg=n, delayed=True)
    if top == 0x0 and byte == 0x23:
        return Insn(f"braf r{n}", "jump", reg=n, delayed=True)
    if top == 0x4 and byte == 0x0B:
        return Insn(f"jsr @r{n}", "calls", reg=n, delayed=True)
    if top == 0x4 and byte == 0x2B:
        return Insn(f"jmp @r{n}", "jump", reg=n, delayed=True)
    if (top, low) in TWO:
        return Insn(TWO[top, low].format(n=n, m=m))
    if top == 0x1:
        return Insn(f"mov.l r{m},@({low * 4},r{n})")
    if top == 0x5:
        return Insn(f"mov.l @({low * 4},r{m}),r{n}")
    if top == 0x7:
        return Insn(f"add #{s8(byte)},r{n}")
    if top == 0x8:
        if n == 0x0:
            return Insn(f"mov.b r0,@({low},r{m})")
        if n == 0x1:
            return Insn(f"mov.w r0,@({low * 2},r{m})")
        if n == 0x4:
            return Insn(f"mov.b @({low},r{m}),r0")
        if n == 0x5:
            return Insn(f"mov.w @({low * 2},r{m}),r0")
        if n == 0x8:
            return Insn(f"cmp/eq #{s8(byte)},r0")
        if n in (0x9, 0xB, 0xD, 0xF):
            name = {0x9: "bt", 0xB: "bf", 0xD: "bt/s", 0xF: "bf/s"}[n]
            return Insn(name, "cond", target=pc + 4 + s8(byte) * 2, delayed=n in (0xD, 0xF))
        return None
    if top == 0x9:
        return Insn(f"mov.w {{}},r{n}", "load", target=pc + 4 + byte * 2, size=2, reg=n)
    if top == 0xA:
        return Insn("bra", "branch", target=pc + 4 + s12(word & 0xFFF) * 2, delayed=True)
    if top == 0xB:
        return Insn("bsr", "call", target=pc + 4 + s12(word & 0xFFF) * 2, delayed=True)
    if top == 0xC:
        if n == 0x3:
            return Insn(f"trapa #{byte}")
        if n == 0x7:
            return Insn("mova {},r0", "mova", target=((pc + 4) & ~3) + byte * 4, size=4, reg=0)
        if 0xC0 | n in GBR:
            text, scale = GBR[0xC0 | n]
            return Insn(text.format(d=byte * scale))
        return Insn(IMM[0xC0 | n].format(i=byte))
    if top == 0xD:
        return Insn(f"mov.l {{}},r{n}", "load", target=((pc + 4) & ~3) + byte * 4, size=4, reg=n)
    if top == 0xE:
        return Insn(f"mov #{s8(byte)},r{n}")
    return None


def text(insn, label=None):
    """label replaces the address of the target."""
    if insn.target is None:
        return insn.text
    where = label or f"0x{insn.target:08X}"
    if insn.kind in ("load", "mova"):
        return insn.text.format(where)
    return f"{insn.text} {where}"

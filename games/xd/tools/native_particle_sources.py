"""Generate the PC particle engine sources from the pinned game snapshot."""

import re
import sys
from pathlib import Path


_COMMENT = re.compile(r'("(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\')|/\*.*?\*/|//[^\n]*', re.S)


def without_comments(text):
    """The code alone. The Mac build reads the public decomp, whose files have no comments, so nothing here may look for one:
    both the sources and the texts searched for go through this. Lines left empty go too, as in the public files."""
    out = re.sub(r"^([ \t]*)/\*[^*\n]*\*/[ \t]*", r"\1", text, flags=re.M)   # ("    /* 0x08 */ u8 bank;")
    out = _COMMENT.sub(lambda m: m[1] or " ", out)
    return "\n".join(line for line in (part.rstrip() for part in out.split("\n")) if line) + "\n"


def replace(text, old, new, count=1):
    found = text.count(old)
    if found != count:
        raise ValueError(f"Expected {count} copies of {old!r}, found {found}")
    return text.replace(old, new)


def in_struct(text, opening, changes):
    """Change lines inside the one struct that starts with this text."""
    if text.count(opening) != 1:
        raise ValueError(f"Expected one {opening!r}, found {text.count(opening)}")
    start = text.index(opening)
    end = text.index("\n};", start)
    body = text[start:end]
    for pattern, new in changes:
        body, found = re.subn(pattern, new, body, flags=re.M)
        if found != 1:
            raise ValueError(f"Expected one {pattern!r} in {opening!r}, found {found}")
    return text[:start] + body + text[end:]


def widen_bank_field(text, after_padding):
    """Move the bank ID into existing alignment padding in the 64-bit layout."""
    text = replace(text, "u8 bank;", "u8 padBank;")
    return replace(text, after_padding, "    s32 bank;\n" + after_padding)


def game_banks(text):
    # (the bank's own struct: its u8 id becomes padding, so busy stays at offset 4, and a wide id follows the camera)
    text, found = re.subn(r"(struct _GSparticleBank \{[^}]*?)\bu8 id;([^}]*?HSD_CObj\* camera;\n)(\})",
                          r"\1u8 pad1;\2    s32 id;\n\3", text)
    if found != 1:
        raise ValueError(f"Expected one _GSparticleBank with an id and a camera, found {found}")
    text = replace(text, "static u8* _particleBankStructList;\nstatic u32 _particleBankStructCount;",
                   '#include "particle_bank_storage.inl"')
    start = text.index("static inline ParticleBankStruct* _particleFindFreeBank()")
    end = text.index('#pragma push', start)
    text = text[:start] + text[end:]
    start = text.index("    u32 i;", text.index("void GSparticleInit(u32 count) {"))
    end = text.index("    psSetToken(0);", start)
    text = (
        text[:start]
        + """    memset(g_particle_cameras, 0, sizeof(g_particle_cameras));
    g_particle_cameras_count = 0;
    PortXD_ParticleBankHeap = GSmemGetCurrentHeap();
    while (static_cast<u32>(particleBankCount) < count && growParticleBankPages()) {
    }
"""
        + text[end:]
    )
    start = text.index("    ParticleBankStruct* bank = _particleBankAlloc();")
    end = text.index("    bank->camera = 0;", start)
    text = (
        text[:start]
        + """    ParticleBankStruct* bank = allocateParticleBank();
    if (bank == NULL) {
        return NULL;
    }
"""
        + text[end:]
    )
    text = replace(text, "        case 0x47505431:\n",
                   "        case 0x47505431:\n"
                   "            if (!PortXD_ReserveParticleBank(bank->id)) {\n"
                   "                goto fail;\n"
                   "            }\n")
    text = replace(text, "            psInitDataBank(id,", "            psInitDataBank(bank->id,")
    text = replace(text, "    bank->id = id;\n", "")
    text = replace(text, "(*(u8 *)&((_GSparticleBank*)(p0))->id)", "((_GSparticleBank*)p0)->id")
    text = replace(text, "    u32 bankIndex;", "    s32 bankIndex;")
    text = replace(text, "bankIndex < _particleBankStructCount", "bankIndex < particleBankCount")
    text = replace(text, "&((_GSparticleBank*)_particleBankStructList)[bankIndex]",
                   "particleBankAt(bankIndex)")
    text = replace(text, """    var_r30 = 0U;
    var_r31 = 0;
    while (var_r30 < (u32) _particleBankStructCount) {
        temp_r26 = &_particleBankStructList[var_r31];""",
                   """    for (s32 bankIndex = 0; bankIndex < particleBankCount; ++bankIndex) {
        temp_r26 = (u8*)particleBankAt(bankIndex);""")
    text = replace(text, "        var_r31 += sizeof(_GSparticleBank);\n        var_r30 += 1;\n", "")
    return text


def replace_bank_tables(text, texture_type, command_type=None):
    # The file bytes and their endian/pointer conversions stay in the snapshot code.
    table_fields = {
        "psNumCmdList": "commandCount",
        "psBankRef": "references",
        "psFormGroupArray": "forms",
        "psTexGroupArray": "textures",
        "psCmdListArray": "commands",
    }
    types = {"textures": texture_type, "commands": command_type}

    def access(match):
        field = table_fields[match[1]]
        expression = f"PortXD_ParticleBanks[{match[2]}].{field}"
        if field in types:
            return f"((const gc_ptr32({types[field]})*){expression})"
        return expression

    return re.sub(r"\b(" + "|".join(table_fields) + r")\[([^\]]+)\]", access, text)


def particle(text):
    # (by struct, with any indent: the public files keep one space where a "/* 0x08 */" stood)
    text = in_struct(text, "#else\nstruct PSGenerator {", [
        (r"^([ ]*)u8 bank;$", r"\1u8 padBank;"),
        (r"^([ ]*)void\* linkedJObj;$", r"\1s32 bank;\n\1void* linkedJObj;")])
    text = in_struct(text, "struct PSParticle {", [
        (r"^([ ]*)u8 bank;$", r"\1u8 padBank;"),
        (r"^([ ]*)u16 familyId;$", r"\1u16 familyId;\n\1s32 bank;")])
    start = text.index("s32 psNumCmdList[64];")
    end = text.index("extern PSGenerator* activeGenerator;", start)
    text = text[:start] + """void* GSmemAllocHeap(s32 heap, u32 bytes);
void GSmemFreeHeap(s32 heap, void* data);

PortXDParticleBankData* PortXD_ParticleBanks;
s32 PortXD_ParticleBankCount;

int PortXD_ReserveParticleBank(s32 bank)
{
    const s32 maxCount = UINT_MAX / sizeof(PortXDParticleBankData);
    if (bank < 0 || bank >= maxCount) {
        return 0;
    }
    if (bank < PortXD_ParticleBankCount) {
        return 1;
    }
    s32 count = PortXD_ParticleBankCount ? PortXD_ParticleBankCount : 32;
    while (count <= bank) {
        count = count > maxCount / 2 ? bank + 1 : count * 2;
    }
    PortXDParticleBankData* banks = GSmemAllocHeap(PortXD_ParticleBankHeap, count * sizeof(*banks));
    if (!banks) {
        return 0;
    }
    if (PortXD_ParticleBanks) {
        memcpy(banks, PortXD_ParticleBanks, PortXD_ParticleBankCount * sizeof(*banks));
        GSmemFreeHeap(PortXD_ParticleBankHeap, PortXD_ParticleBanks);
    }
    memset(banks + PortXD_ParticleBankCount, 0,
           (count - PortXD_ParticleBankCount) * sizeof(*banks));
    PortXD_ParticleBanks = banks;
    PortXD_ParticleBankCount = count;
    return 1;
}

static void clearParticleBanks(void)
{
    if (PortXD_ParticleBanks) {
        memset(PortXD_ParticleBanks, 0, PortXD_ParticleBankCount * sizeof(*PortXD_ParticleBanks));
    }
}

""" + text[end:]
    text = replace(text, """    for (i = 0; i < 64; i++) {
        psNumCmdList[i] = 0;
        psNumTexGroup[i] = 0;
        psCmdListArray[i] = NULL;
        psTexGroupArray[i] = NULL;
        psFormGroupArray[i] = NULL;
        ptclref[i] = NULL;
    }""", "    clearParticleBanks();", count=2)
    text = replace(text, "void psRemoveParticle(void)\n{\n    int i;\n", "void psRemoveParticle(void)\n{\n")
    text = replace(text, "    if (bank < 0x40) {", "    if (PortXD_ReserveParticleBank(bank)) {")
    text = replace(text, "    if (bank >= 0x40) {", "    if (bank < 0 || bank >= PortXD_ParticleBankCount) {")
    text = replace(text, "if (id >= psNumCmdList[bank])", "if (id < 0 || id >= psNumCmdList[bank])")
    text = replace(text, "    psNumTexGroup[bank] = GC_BES32(*texBank);\n", "")
    fields = {
        "ptclref[bank] = ref": "references = ref",
        "psTexGroupArray[bank] = (gc_ptr32(PSTexGroup)*) (texBank + 1)": "textures = texBank + 1",
        "psFormGroupArray[bank] = (gc_ptr32(PSFormGroup)*) (formBank + 1)": "forms = formBank + 1",
        "psFormGroupArray[bank] = NULL": "forms = NULL",
        "psCmdListArray[bank] = (gc_ptr32(PSCmdList)*) (cmdBank + 2)": "commands = cmdBank + 2",
        "psCmdListArray[bank] = (gc_ptr32(PSCmdList)*) (cmdBank + 3 - count)": "commands = cmdBank + 3 - count",
    }
    for old, new in fields.items():
        text = replace(text, old, "PortXD_ParticleBanks[bank]." + new)
    return "#include <limits.h>\n#include <string.h>\n" + replace_bank_tables(
        text, "PSTexGroup", "PSCmdList")


def generator(text):
    text = replace(text, """extern s32 psNumCmdList[64];
extern gc_ptr32(HSD_PSCmdList)* psCmdListArray[64];
extern gc_ptr32(HSD_PSTexGroup)* psTexGroupArray[64];\n""", "")
    text = replace(text, "if (bank >= 64)", "if (bank < 0 || bank >= PortXD_ParticleBankCount)")
    text = replace(text, "if (id >= psNumCmdList[bank])", "if (id < 0 || id >= psNumCmdList[bank])")
    return replace_bank_tables(text, "HSD_PSTexGroup", "HSD_PSCmdList")


def interpreter(text):
    text = replace(text, "#define PS_NUM_BANK 64\n", "")
    text = replace(text, """extern u32* ptclref[PS_NUM_BANK];
extern gc_ptr32(HSD_PSTexGroup)* psTexGroupArray[PS_NUM_BANK];\n""", "")
    text = replace(text, "#define psBankRef ptclref\n#define psTexGroupArray psTexGroupArray\n", "")
    particle_start = text.index("typedef struct HSD_Particle {")
    generator_start = text.index("typedef struct HSD_Generator {", particle_start)
    return (
        text[:particle_start]
        + widen_bank_field(text[particle_start:generator_start],
                           "    u8* cmdList;\n")
        + widen_bank_field(text[generator_start:], "    HSD_JObj* jobj;\n")
    )


def structs(text):
    particle_start = text.index("struct HSD_Particle {")
    generator_start = text.index("struct HSD_Generator {", particle_start)
    return (
        text[:particle_start]
        + widen_bank_field(text[particle_start:generator_start],
                           "    u8* cmdList;\n")
        + widen_bank_field(text[generator_start:], "    HSD_JObj* jobj;\n")
    )


def generate(source, headers, dest):
    name = source.name
    text = source.read_text(encoding="utf-8")
    # The disc-table pass wraps some stripped sources in a generated TU.
    # Rewrite the implementation and preserve its generated registrations.
    wrapper = re.search(r'^#include "([^"]+/stripped/[^"]+\.cpp)"', text, re.M)
    if wrapper:
        impl = Path(wrapper[1])
        if impl.name != name:
            raise ValueError(f"Unexpected particle wrapper in {source}")
        text = text[:wrapper.start()] + impl.read_text(encoding="utf-8") + text[wrapper.end():]
    text = '#include "particle_bank_storage.h"\n' + without_comments(text)
    if name == "GSparticle.cpp":
        text = game_banks(text)
    elif name == "particle.cpp":
        text = particle(text)
    elif name == "generator.cpp":
        text = generator(text)
    elif name == "psinterpret.cpp":
        text = replace_bank_tables(interpreter(text), "HSD_PSTexGroup")
    elif name == "psdisp.cpp":
        text = replace_bank_tables(text, "HSD_PSTexGroup")
    else:
        raise ValueError(f"Unexpected source: {source}")

    if name in {"psdisp.cpp", "generator.cpp"}:
        # particle.h transitively includes the original psstructs.h. Load
        # the port layout first so every include sees the same definition.
        text = '#include "particle_bank_structs.h"\n' + text
    if name in {"particle.cpp", "psdisp.cpp", "psinterpret.cpp"}:
        particle_type, generator_type, jobj = (
            ("PSParticle", "PSGenerator", "linkedJObj") if name == "particle.cpp"
            else ("HSD_Particle", "HSD_Generator", "jobj")
        )
        text += f"""
#include <stddef.h>
static_assert(offsetof({particle_type}, bank) == 0x24 &&
              offsetof({particle_type}, cmdList) == 0x28,
              "The wider particle bank ID must fit in the original padding");
static_assert(offsetof({generator_type}, bank) == 0xBC &&
              offsetof({generator_type}, {jobj}) == 0xC0,
              "The wider generator bank ID must fit in the original padding");
"""
    dest.parent.mkdir(parents=True, exist_ok=True)
    if not dest.exists() or dest.read_text(encoding="utf-8") != text:
        dest.write_text(text, encoding="utf-8")
    if name in {"psdisp.cpp", "generator.cpp"}:
        out = dest.parent / "particle_bank_structs.h"
        text = structs(without_comments(headers.read_text(encoding="utf-8")))
        if not out.exists() or out.read_text(encoding="utf-8") != text:
            out.write_text(text, encoding="utf-8")


if __name__ == "__main__":
    generate(*(Path(arg) for arg in sys.argv[1:]))

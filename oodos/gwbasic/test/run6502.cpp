/**
 * @file run6502.cpp
 * @brief Runs GW-BASIC's flat test image on the emulator's W65C02S core, as a `.COM` would run under OODOS.
 * @copyright Copyright (c) 2026 Jefferson J. Hunt (MIT)
 *
 *   run6502 flat.bin [--load ADDR:FILE]... [--dump ADDR:LEN:FILE]... [--count ADDR]... [--outcount ADDR]
 *                    [--max N] [--input FILE]
 *   run6502 flat.bin --ooap-operands IN.vec --out OUT.gwb --commit HEX40 --build NAME [--max N]
 *
 * From the size spike's (oodos/spike/gwbasic/run6502.cpp), for the port's
 * flat image (test/flat.cfg, check.py). The image loads at $0300 and starts
 * there with S = $FF, as OODOS will start a `.COM`. The base page is OODOS's
 * (hw/oodos.md, "What a program sees"): $0200 is the warm boot and $0203 the
 * BDOS entry, which this runner answers itself instead of executing, so the
 * image calls the BDOS the way a real program will (function in Y, byte
 * parameter in A) and nothing else:
 *
 *   0   warm boot: stop
 *   2   console output: the character in A, to stdout
 *   5   LST: output: dropped (no printer), as OODOS's LPT takes and drops
 *   6   raw console: a key ($FF, $FE) is none, A = 0; a character, to stdout
 *   9   print string: the string at A (low) and X (high), to its '$'
 *   10  read a line: the next of --input's lines, echoed as function 10 echoes
 *       it (the characters the buffer holds first, then the line, then CR);
 *       with none left it stops, as the warm boot: GW-BASIC's READY asks for
 *       one when a program has ended
 *   11  console status: no key, A = 0
 *   26  the DMA address: kept, for function 10 with A/X = 0
 *   109 the console mode: A = X = 0
 *
 * A jump to $0200 also stops, and so does STP. Then each --dump writes LEN
 * bytes from ADDR to FILE, for the checker to read; --count reports how many
 * times the PC reached ADDR (a routine's entry), for the far-call estimates;
 * --outcount keeps a 16-bit count of the characters output at ADDR, in the
 * image's memory, so the harness can tell what each vector printed.
 * Numbers are hex with an optional $ or 0x, except --max, which is decimal.
 *
 * Everything outside the CPU is a flat 64 KB of RAM: the image touches no
 * I/O.
 *
 * --ooap-operands (APD1, ooap's contract (d), contracts/gwbasic.md): reads a
 * vectors file of ooap's contract (c) (contracts/vectors.md) and writes OUT,
 * the same records answered by GW-BASIC's own routines, through the harness's
 * math vectors (harness.s), PER_RUN a run. Only what contract (d) covers is
 * taken: MBF mode with SINGLE (mode $80), MBF32 operands, and
 *
 *   FADD FSUB FMUL FDIV ($08-$0B)  $FADDS $FSUBS $FMULS $FDIVS: A op B
 *   FINT ($10), FTRUNC ($11)       INT, FIX ($INT, FIXER) of B
 *   FLD ($01) from MBF32           CDBL ($CDS) of A: its records to MBF64
 *   FLD ($01) from MBF64           CSNG ($CSD) of A: its records to MBF32
 *   FTOA ($30)                     STR$ ($FOUT) of A: the text, sign or space first
 *   ATOF ($31)                     VAL (CHRGTR, $FINDB) of the text, then $FS
 *
 * FLD's other records (the formats GW-BASIC hasn't) are left out, so OUT
 * may hold fewer records than IN; anything else contract (d) doesn't cover
 * is refused (exit 2). OUT's header is contract (d)'s: the magic OOAPGWB,
 * --commit (the oodos commit) at +32, --build (the sign-on's name) at +72,
 * the source 2, the mode's version 1 and IN's CRC-32 at +106. A record keeps
 * IN's operation, mode, formats, operands and text, and holds GW-BASIC's
 * answer, exactness 0, no cycles. ERRCODE is what GW-BASIC printed or raised:
 * "Overflow" OVF, "Division by zero" DZ, an Illegal function call OPERR; an
 * underflow is GW-BASIC's silent 0 (no UNF). A result with exponent 0 is
 * written as 0, every byte, as a store of 0 is.
 */

#include "cpu6502.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

using namespace ooe::emu;

namespace
{
    class FlatBus : public Bus
    {
    public:
        uint8_t read(uint16_t addr) override { return mem_[addr]; }
        void write(uint16_t addr, uint8_t data) override { mem_[addr] = data; }
        uint8_t peek(uint16_t addr) const override { return mem_[addr]; }

        uint8_t &at(uint16_t addr) { return mem_[addr]; }

    private:
        std::array<uint8_t, 65536> mem_{};
    };

    constexpr uint16_t LOAD = 0x0300;
    constexpr uint16_t WBOOT = 0x0200;
    constexpr uint16_t BDOS = 0x0203;
    constexpr uint16_t TPA_TOP = 0xCBF0; // the flat image's control block (harness.s): CLEAR's MAXMEM below it

    unsigned long parse_hex(const std::string &s)
    {
        std::string t = s;
        if (!t.empty() && t[0] == '$')
            t = t.substr(1);
        return std::strtoul(t.c_str(), nullptr, 16);
    }

    bool read_file(const std::string &path, std::vector<uint8_t> &bytes)
    {
        std::ifstream in(path, std::ios::binary);
        if (!in)
        {
            std::fprintf(stderr, "run6502: cannot read %s\n", path.c_str());
            return false;
        }
        bytes.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
        return true;
    }

    bool put(FlatBus &bus, uint16_t addr, const std::vector<uint8_t> &bytes, const std::string &what)
    {
        if (addr + bytes.size() > 0x10000)
        {
            std::fprintf(stderr, "run6502: %s does not fit at $%04X\n", what.c_str(), addr);
            return false;
        }
        for (size_t i = 0; i < bytes.size(); ++i)
            bus.at(static_cast<uint16_t>(addr + i)) = bytes[i];
        return true;
    }

    bool load(FlatBus &bus, uint16_t addr, const std::string &path)
    {
        std::vector<uint8_t> bytes;
        return read_file(path, bytes) && put(bus, addr, bytes, path);
    }

    struct Dump
    {
        uint16_t addr;
        size_t len;
        std::string path;
    };

    struct Count
    {
        uint16_t addr;
        unsigned long hits;
    };

    // One run of the image: its settings, and what it leaves.
    struct Run
    {
        std::vector<Count> counts;
        unsigned long long max_steps = 2'000'000'000ULL;
        long outcount = -1;
        std::vector<std::string> input; // --input's lines, for function 10
        std::string *capture = nullptr; // the console's output, here rather than stdout
        unsigned long long steps = 0;
        unsigned long long cycles = 0;
    };

    // Runs the image in bus from $0300 until it stops: 0, or 1 with the reason on stderr.
    int run(FlatBus &bus, Run &o)
    {
        size_t next_line = 0;
        uint16_t dma = 0x0280;

        // The base page: JMP to itself at the warm boot, and the BDOS entry's
        // operand holds the top of the TPA + 1, as CP/M's address 6 does.
        bus.at(WBOOT) = 0x4C;
        bus.at(WBOOT + 1) = WBOOT & 0xFF;
        bus.at(WBOOT + 2) = WBOOT >> 8;
        bus.at(BDOS) = 0x4C;
        bus.at(BDOS + 1) = TPA_TOP & 0xFF;
        bus.at(BDOS + 2) = TPA_TOP >> 8;

        Cpu6502 cpu(bus, Cpu6502::Model::W65C02S);
        cpu.set_regs(Registers{LOAD, 0xFF, 0, 0, 0, Cpu6502::FLAG_U | Cpu6502::FLAG_I});

        unsigned long long steps = 0;
        bool done = false;
        auto emit = [&](uint8_t ch) {
            if (o.capture)
                o.capture->push_back(static_cast<char>(ch));
            else
                std::fputc(ch, stdout);
        };
        auto counted = [&](unsigned n) {
            if (o.outcount < 0)
                return;
            const auto at = static_cast<uint16_t>(o.outcount);
            const unsigned c = (bus.at(at) | (bus.at(static_cast<uint16_t>(at + 1)) << 8)) + n;
            bus.at(at) = static_cast<uint8_t>(c);
            bus.at(static_cast<uint16_t>(at + 1)) = static_cast<uint8_t>(c >> 8);
        };
        for (; steps < o.max_steps && !done; ++steps)
        {
            Registers r = cpu.regs();
            for (Count &c : o.counts)
                if (r.pc == c.addr)
                    ++c.hits;
            if (r.pc == WBOOT)
                break;
            if (r.pc == BDOS)
            {
                switch (r.y)
                {
                case 0:
                    done = true;
                    break;
                case 2:
                    emit(r.a);
                    counted(1);
                    break;
                case 5:
                    break;
                case 26:
                    dma = static_cast<uint16_t>(r.x << 8 | r.a);
                    break;
                case 6:
                    if (r.a >= 0xFD)
                        r.a = 0;
                    else
                    {
                        emit(r.a);
                        counted(1);
                    }
                    r.x = 0;
                    break;
                case 10:
                {
                    if (next_line >= o.input.size())
                    {
                        done = true;
                        break;
                    }
                    const auto buf = static_cast<uint16_t>((r.a | r.x) ? (r.x << 8 | r.a) : dma);
                    const unsigned size = bus.at(buf) ? bus.at(buf) : 1u;
                    std::string line;
                    if (!(r.a | r.x)) // the characters already there, as if typed
                        for (unsigned n = 0; n < size && bus.at(static_cast<uint16_t>(buf + 2 + n)); ++n)
                            line += static_cast<char>(bus.at(static_cast<uint16_t>(buf + 2 + n)));
                    line += o.input[next_line++];
                    if (line.size() > size)
                        line.resize(size);
                    for (size_t n = 0; n < line.size(); ++n)
                    {
                        bus.at(static_cast<uint16_t>(buf + 2 + n)) = static_cast<uint8_t>(line[n]);
                        emit(static_cast<uint8_t>(line[n]));
                    }
                    emit('\r');
                    counted(static_cast<unsigned>(line.size() + 1));
                    bus.at(static_cast<uint16_t>(buf + 1)) = static_cast<uint8_t>(line.size());
                    r.a = 0;
                    r.x = 0;
                    break;
                }
                case 11:
                case 109:
                    r.a = 0;
                    r.x = 0;
                    break;
                case 9:
                    for (unsigned n = 0;
                         n < 0x10000 && bus.at(static_cast<uint16_t>((r.x << 8 | r.a) + n)) != '$'; ++n)
                    {
                        emit(bus.at(static_cast<uint16_t>((r.x << 8 | r.a) + n)));
                        counted(1);
                    }
                    break;
                default:
                    std::fprintf(stderr, "run6502: BDOS function %u is not answered here\n", r.y);
                    return 1;
                }
                // Return as the BDOS would: RTS.
                const uint16_t lo = bus.at(static_cast<uint16_t>(0x100 + static_cast<uint8_t>(r.s + 1)));
                const uint16_t hi = bus.at(static_cast<uint16_t>(0x100 + static_cast<uint8_t>(r.s + 2)));
                r.s = static_cast<uint8_t>(r.s + 2);
                r.pc = static_cast<uint16_t>(((hi << 8) | lo) + 1);
                cpu.set_regs(r);
                continue;
            }
            cpu.step();
            if (cpu.state() == Cpu6502::State::Stopped)
                break;
        }
        if (!o.capture)
            std::fflush(stdout);
        o.steps = steps;
        o.cycles = static_cast<unsigned long long>(cpu.cycles());
        if (steps >= o.max_steps)
        {
            std::fprintf(stderr, "run6502: no stop within %llu instructions (PC $%04X)\n", o.max_steps,
                         cpu.regs().pc);
            return 1;
        }
        return 0;
    }

    // --- --ooap-operands: ooap's contract (d) -----------------------------------------------------

    // ooap's codes: the operations (contract (a)'s CMD), the formats, ERRCODE's bits.
    constexpr unsigned OP_FLD = 0x01, OP_FADD = 0x08, OP_FSUB = 0x09, OP_FMUL = 0x0A, OP_FDIV = 0x0B;
    constexpr unsigned OP_FINT = 0x10, OP_FTRUNC = 0x11, OP_FTOA = 0x30, OP_ATOF = 0x31;
    constexpr uint8_t FMT_MBF32 = 6, FMT_MBF64 = 7;
    constexpr uint8_t MODE_MBF_SINGLE = 0x80;
    constexpr uint8_t E_OVF = 0x01, E_DZ = 0x04, E_OPERR = 0x08;
    constexpr size_t HDR = 128, REC = 96;
    constexpr uint8_t MODE_VERSION = 1; // the runner's mode's version, contract (d)'s +105

    // The harness (harness.s): its control block, its vectors, their operations.
    constexpr uint16_t CTRL = 0xCBF0, OUTCNT = 0xCBFE, VECTORS = 0xCC00;
    constexpr size_t VLEN = 80, PER_RUN = 160, TEXTMAX = 23;
    constexpr uint8_t H_ADD = 1, H_SUB = 2, H_MUL = 3, H_DIV = 4, H_INT = 8, H_FIX = 9, H_FOUT = 17, H_CSD = 20;
    constexpr uint8_t H_CDS = 50, H_VAL = 51;
    constexpr uint8_t VT_SNG = 4, VT_DBL = 8;
    // GW-BASIC's error numbers: Illegal function call, Overflow, Division by zero.
    constexpr uint8_t ERR_FC = 5, ERR_OV = 6, ERR_DZ = 11;

    uint32_t crc32(const std::vector<uint8_t> &data)
    {
        uint32_t crc = 0xFFFFFFFFu;
        for (uint8_t b : data)
        {
            crc ^= b;
            for (int k = 0; k < 8; ++k)
                crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
        }
        return ~crc;
    }

    unsigned le16(const uint8_t *p) { return static_cast<unsigned>(p[0] | (p[1] << 8)); }
    uint32_t le32(const uint8_t *p)
    {
        return static_cast<uint32_t>(p[0]) | static_cast<uint32_t>(p[1]) << 8 | static_cast<uint32_t>(p[2]) << 16 |
               static_cast<uint32_t>(p[3]) << 24;
    }

    // A record the harness answers: where it came from, and the vector that asks it.
    struct Job
    {
        const uint8_t *rec;
        std::array<uint8_t, VLEN> vec{};
        uint8_t want_typ;
    };

    int ooap_fail(const std::string &in, size_t index, const char *why)
    {
        std::fprintf(stderr, "run6502: %s, record %zu: %s\n", in.c_str(), index, why);
        return 2;
    }

    int ooap_mode(const std::string &image, const std::string &in, const std::string &out, const std::string &commit,
                  const std::string &build, unsigned long long max_steps)
    {
        if (commit.size() != 40 || commit.find_first_not_of("0123456789abcdef") != std::string::npos)
        {
            std::fprintf(stderr, "run6502: --commit must be 40 lower-case hex digits\n");
            return 2;
        }
        if (build.empty() || build.size() > 32)
        {
            std::fprintf(stderr, "run6502: --build must be 1 to 32 characters\n");
            return 2;
        }
        std::vector<uint8_t> img, vec;
        if (!read_file(image, img) || !read_file(in, vec))
            return 2;
        if (vec.size() < HDR || std::memcmp(vec.data(), "OOAPVEC", 8) != 0 || le16(&vec[10]) != HDR ||
            le16(&vec[12]) != REC)
        {
            std::fprintf(stderr, "run6502: %s is not a vectors file of contract (c)\n", in.c_str());
            return 2;
        }
        const uint32_t n = le32(&vec[20]);
        if (vec.size() != HDR + REC * static_cast<size_t>(n))
        {
            std::fprintf(stderr, "run6502: %s: %u records, but %zu bytes\n", in.c_str(), n, vec.size());
            return 2;
        }
        const unsigned op = le16(&vec[16]);
        const uint8_t mode = vec[18], fmt = vec[19];
        // Contract (d)'s table: MBF mode with SINGLE, MBF32 operands but CSNG's MBF64.
        const bool covered = mode == MODE_MBF_SINGLE &&
                             ((fmt == FMT_MBF32 && (op == OP_FADD || op == OP_FSUB || op == OP_FMUL ||
                                                    op == OP_FDIV || op == OP_FINT || op == OP_FTRUNC ||
                                                    op == OP_FTOA || op == OP_ATOF || op == OP_FLD)) ||
                              (fmt == FMT_MBF64 && op == OP_FLD));
        if (!covered)
        {
            std::fprintf(stderr, "run6502: %s: operation $%02X, mode $%02X, format %u: not in contract (d)\n",
                         in.c_str(), op, mode, fmt);
            return 2;
        }

        std::vector<Job> jobs;
        size_t left_out = 0;
        for (size_t i = 0; i < n; ++i)
        {
            const uint8_t *r = &vec[HDR + REC * i];
            if (le16(r) != op || r[2] != mode || r[3] != fmt)
                return ooap_fail(in, i, "its operation, mode or format isn't the header's");
            Job j{r, {}, VT_SNG};
            const uint8_t *a = r + 4, *b = r + 12;
            auto put_single = [&](const uint8_t *x) { std::memcpy(&j.vec[4], x, 4); };
            j.vec[1] = VT_SNG;
            switch (op)
            {
            case OP_FADD:
            case OP_FSUB:
            case OP_FMUL:
            case OP_FDIV:
                if (r[38] != FMT_MBF32)
                    return ooap_fail(in, i, "its result's format isn't MBF32");
                j.vec[0] = static_cast<uint8_t>(H_ADD + (op - OP_FADD));
                put_single(a);
                std::memcpy(&j.vec[12], b, 4);
                break;
            case OP_FINT:
            case OP_FTRUNC:
                if (r[38] != FMT_MBF32)
                    return ooap_fail(in, i, "its result's format isn't MBF32");
                j.vec[0] = op == OP_FINT ? H_INT : H_FIX;
                put_single(b); // a unary command reads B, the source
                break;
            case OP_FLD:
                if (fmt == FMT_MBF32 && r[38] == FMT_MBF64)
                {
                    j.vec[0] = H_CDS;
                    put_single(a);
                    j.want_typ = VT_DBL;
                }
                else if (fmt == FMT_MBF64 && r[38] == FMT_MBF32)
                {
                    j.vec[0] = H_CSD;
                    j.vec[1] = VT_DBL;
                    std::memcpy(&j.vec[4], a, 8);
                }
                else
                {
                    ++left_out; // a format GW-BASIC hasn't, or a load to its own format: not contract (d)'s
                    continue;
                }
                break;
            case OP_FTOA:
                j.vec[0] = H_FOUT;
                put_single(a);
                break;
            case OP_ATOF:
            {
                if (r[38] != FMT_MBF32)
                    return ooap_fail(in, i, "its result's format isn't MBF32");
                const size_t len = strnlen(reinterpret_cast<const char *>(r + 48), 32);
                if (len > TEXTMAX)
                    return ooap_fail(in, i, "its text is longer than the harness's 23 characters");
                j.vec[0] = H_VAL;
                std::memcpy(&j.vec[56], r + 48, len);
                break;
            }
            default:
                return ooap_fail(in, i, "not in contract (d)");
            }
            jobs.push_back(j);
        }

        // The harness runs them, PER_RUN at a time, each run on a fresh image.
        std::vector<uint8_t> result(HDR + REC * jobs.size(), 0);
        size_t zeroed = 0;
        for (size_t start = 0; start < jobs.size(); start += PER_RUN)
        {
            const size_t count = std::min(PER_RUN, jobs.size() - start);
            FlatBus bus;
            std::vector<uint8_t> data;
            for (size_t k = 0; k < count; ++k)
                data.insert(data.end(), jobs[start + k].vec.begin(), jobs[start + k].vec.end());
            const std::vector<uint8_t> ctrl{0, 0, static_cast<uint8_t>(count), static_cast<uint8_t>(count >> 8)};
            if (!put(bus, LOAD, img, image) || !put(bus, CTRL, ctrl, "the control block") ||
                !put(bus, VECTORS, data, "the vectors"))
                return 2;
            std::string printed;
            Run o;
            o.max_steps = max_steps;
            o.outcount = OUTCNT;
            o.capture = &printed;
            if (run(bus, o))
                return 1;
            size_t at = 0;
            for (size_t k = 0; k < count; ++k)
            {
                const size_t index = start + k;
                const Job &j = jobs[index];
                uint8_t v[VLEN];
                for (size_t m = 0; m < VLEN; ++m)
                    v[m] = bus.at(static_cast<uint16_t>(VECTORS + VLEN * k + m));
                const std::string said = printed.substr(std::min(at, printed.size()), v[3]);
                at += v[3];
                uint8_t errcode = 0;
                if (said == "Overflow\r\n")
                    errcode = E_OVF;
                else if (said == "Division by zero\r\n")
                    errcode = E_DZ;
                else if (!said.empty())
                    return ooap_fail(in, index, ("GW-BASIC printed something unmapped: " + said).c_str());
                uint8_t *w = &result[HDR + REC * index];
                std::memcpy(w, j.rec, 20);       // the operation, mode, format and operands
                std::memcpy(w + 48, j.rec + 48, 32); // the text in (ATOF's)
                w[38] = j.rec[38];
                if (v[22])
                {
                    // An error GW-BASIC raised: no value; its bit.
                    if (v[22] == ERR_OV)
                        errcode |= E_OVF;
                    else if (v[22] == ERR_DZ)
                        errcode |= E_DZ;
                    else if (v[22] == ERR_FC)
                        errcode |= E_OPERR;
                    else
                        return ooap_fail(in, index, "GW-BASIC raised an error contract (d) doesn't map");
                }
                else if (op == OP_FTOA)
                {
                    std::memset(w + 48, 0, 32);
                    for (size_t m = 0; m < TEXTMAX && v[32 + m]; ++m)
                        w[48 + m] = v[32 + m];
                }
                else
                {
                    if (v[20] != j.want_typ)
                        return ooap_fail(in, index, "GW-BASIC's result isn't of the type expected");
                    if (j.want_typ == VT_DBL)
                        std::memcpy(w + 20, v + 24, 8);
                    else
                        std::memcpy(w + 20, v + 28, 4);
                    const size_t len = j.want_typ == VT_DBL ? 8 : 4;
                    if (w[20 + len - 1] == 0) // exponent 0: the value 0, written as a store of 0 writes it
                    {
                        bool any = false;
                        for (size_t m = 0; m < len; ++m)
                            any |= w[20 + m] != 0;
                        if (any)
                            ++zeroed;
                        std::memset(w + 20, 0, len);
                    }
                }
                w[36] = errcode;
                w[37] = 0; // exact
            }
            if (at != printed.size())
            {
                std::fprintf(stderr, "run6502: %s: the output's %zu characters aren't the vectors' %zu\n",
                             in.c_str(), printed.size(), at);
                return 1;
            }
        }

        // Contract (d)'s header: contract (c)'s with its own fields.
        uint8_t *h = result.data();
        std::memcpy(h, "OOAPGWB", 8);
        std::memcpy(h + 8, &vec[8], 2);   // the contract's version, as the vectors'
        std::memcpy(h + 10, &vec[10], 4); // the header's and a record's lengths
        h[14] = h[15] = 0;                // no cycle counts
        std::memcpy(h + 16, &vec[16], 4); // the operation, mode, format
        const auto records = static_cast<uint32_t>(jobs.size());
        for (int k = 0; k < 4; ++k)
            h[20 + k] = static_cast<uint8_t>(records >> (8 * k));
        std::memcpy(h + 24, &vec[24], 8); // the seed
        std::memcpy(h + 32, commit.data(), 40);
        std::memcpy(h + 72, build.data(), build.size());
        h[104] = 2;
        h[105] = MODE_VERSION;
        const uint32_t crc = crc32(vec);
        for (int k = 0; k < 4; ++k)
            h[106 + k] = static_cast<uint8_t>(crc >> (8 * k));

        std::ofstream f(out, std::ios::binary);
        f.write(reinterpret_cast<const char *>(result.data()), static_cast<std::streamsize>(result.size()));
        if (!f)
        {
            std::fprintf(stderr, "run6502: cannot write %s\n", out.c_str());
            return 2;
        }
        std::fprintf(stderr, "run6502: %s: %u records, %zu answered, %zu left out (not contract (d)'s), %zu zeros "
                             "written whole\n",
                     in.c_str(), n, jobs.size(), left_out, zeroed);
        return 0;
    }
} // namespace

int main(int argc, char **argv)
{
    if (argc < 2)
    {
        std::fprintf(stderr, "usage: run6502 flat.bin [--load ADDR:FILE]... [--dump ADDR:LEN:FILE]... "
                             "[--count ADDR]... [--outcount ADDR] [--max N]\n"
                             "       run6502 flat.bin --ooap-operands IN.vec --out OUT.gwb --commit HEX40 "
                             "--build NAME [--max N]\n");
        return 2;
    }

    FlatBus bus;
    std::vector<Dump> dumps;
    Run o;
    std::string ooap_in, ooap_out, commit, build;

    if (!load(bus, LOAD, argv[1]))
        return 2;
    for (int i = 2; i < argc; ++i)
    {
        const std::string arg = argv[i];
        if (arg == "--load" && i + 1 < argc)
        {
            const std::string v = argv[++i];
            const size_t colon = v.find(':');
            if (colon == std::string::npos || !load(bus, static_cast<uint16_t>(parse_hex(v.substr(0, colon))),
                                                    v.substr(colon + 1)))
                return 2;
        }
        else if (arg == "--dump" && i + 1 < argc)
        {
            const std::string v = argv[++i];
            const size_t a = v.find(':');
            const size_t b = v.find(':', a + 1);
            if (a == std::string::npos || b == std::string::npos)
                return 2;
            dumps.push_back({static_cast<uint16_t>(parse_hex(v.substr(0, a))),
                             static_cast<size_t>(parse_hex(v.substr(a + 1, b - a - 1))), v.substr(b + 1)});
        }
        else if (arg == "--count" && i + 1 < argc)
            o.counts.push_back({static_cast<uint16_t>(parse_hex(argv[++i])), 0});
        else if (arg == "--outcount" && i + 1 < argc)
            o.outcount = static_cast<long>(parse_hex(argv[++i]));
        else if (arg == "--input" && i + 1 < argc)
        {
            std::ifstream f(argv[++i], std::ios::binary);
            if (!f)
                return 2;
            for (std::string l; std::getline(f, l);)
                o.input.push_back(l);
        }
        else if (arg == "--max" && i + 1 < argc)
            o.max_steps = std::strtoull(argv[++i], nullptr, 10);
        else if (arg == "--ooap-operands" && i + 1 < argc)
            ooap_in = argv[++i];
        else if (arg == "--out" && i + 1 < argc)
            ooap_out = argv[++i];
        else if (arg == "--commit" && i + 1 < argc)
            commit = argv[++i];
        else if (arg == "--build" && i + 1 < argc)
            build = argv[++i];
        else
        {
            std::fprintf(stderr, "run6502: unknown argument %s\n", arg.c_str());
            return 2;
        }
    }

    if (!ooap_in.empty() || !ooap_out.empty())
    {
        if (ooap_in.empty() || ooap_out.empty() || !dumps.empty() || !o.counts.empty() || o.outcount >= 0 ||
            !o.input.empty())
        {
            std::fprintf(stderr, "run6502: --ooap-operands and --out go together, with --commit, --build and "
                                 "--max only\n");
            return 2;
        }
        return ooap_mode(argv[1], ooap_in, ooap_out, commit, build, o.max_steps);
    }

    if (run(bus, o))
        return 1;
    for (const Dump &d : dumps)
    {
        std::ofstream out(d.path, std::ios::binary);
        for (size_t i = 0; i < d.len; ++i)
            out.put(static_cast<char>(bus.at(static_cast<uint16_t>(d.addr + i))));
    }
    std::fprintf(stderr, "run6502: %llu instructions, %llu cycles\n", o.steps, o.cycles);
    for (const Count &c : o.counts)
        std::fprintf(stderr, "run6502: $%04X reached %lu times\n", c.addr, c.hits);
    return 0;
}

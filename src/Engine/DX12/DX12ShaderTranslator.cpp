#pragma once

#include "DX12Layer.hpp"
#include <set>

namespace DX12
{
    // ========================
    // Shader Translation
    // ========================

    // Shader Model 1.1 to 3.0 bytecode is translated to Shader Model 5.0 HLSL
    // Every shader shares one interstage layout, D3D12 links the stages by register and D3D9 by semantic
    enum RegisterType : UINT
    {
        REG_TEMP = 0,
        REG_INPUT = 1,
        REG_CONST = 2,
        REG_ADDRTEX = 3,
        REG_RASTOUT = 4,
        REG_ATTROUT = 5,
        REG_TEXCRDOUT = 6,
        REG_CONSTINT = 7,
        REG_COLOROUT = 8,
        REG_DEPTHOUT = 9,
        REG_SAMPLER = 10,
        REG_CONSTBOOL = 14,
        REG_LOOP = 15
    };

    static UINT RegType(DWORD token)
    {
        return ((token >> 28) & 7) | ((token >> 8) & 0x18);
    }

    // Destination and source counts per opcode, for Shader Model 1 tokens that carry no length
    static void OpcodeOperands(UINT op, UINT& dst, UINT& src)
    {
        dst = 1;
        src = 1;
        switch (op)
        {
            case 0: case 28: case 29: case 39: case 42: case 43: case 44: case 0xFFFD: dst = 0; src = 0; break;
            case 25: case 30: case 38: case 40: case 96: dst = 0; src = 1; break;
            case 26: case 27: case 41: case 45: dst = 0; src = 2; break;
            case 2: case 3: case 5: case 8: case 9: case 10: case 11: case 12: case 13: case 17: case 20: case 21:
            case 22: case 23: case 24: case 32: case 33: case 76: case 89: case 94: case 95: src = 2; break;
            case 4: case 18: case 34: case 37: case 80: case 88: case 90: src = 3; break;
            case 93: src = 4; break;
            case 31: case 47: case 48: case 64: case 65: case 66: case 81: case 87: src = 0; break;
        }
    }

    // The last float register of the constant table D3DX stores in a comment, -1 without one
    static int LastTableConstant(const DWORD* comment, size_t length)
    {
        if (length < 8 || comment[0] != MAKEFOURCC('C', 'T', 'A', 'B')) return -1;

        // A D3DXSHADER_CONSTANTTABLE with D3DXSHADER_CONSTANTINFO entries of 20 bytes, offsets relative to it
        const uint8_t* table = reinterpret_cast<const uint8_t*>(comment + 1);
        size_t size = (length - 1) * sizeof(DWORD);
        DWORD count = *reinterpret_cast<const DWORD*>(table + 12), offset = *reinterpret_cast<const DWORD*>(table + 16);
        if (offset > size || count > (size - offset) / 20) return -1;

        int last = -1;
        for (DWORD c = 0; c < count; c++)
        {
            const uint8_t* info = table + offset + c * 20;
            WORD registerSet = *reinterpret_cast<const WORD*>(info + 4), index = *reinterpret_cast<const WORD*>(info + 6), registers = *reinterpret_cast<const WORD*>(info + 8);
            if (registerSet == 2 && registers)
            {
                last = std::max(last, index + registers - 1);
            }
        }

        return last;
    }

    // ps_1_x instructions that sample the texture of the stage their destination register stands for
    static bool SamplesStage(UINT op)
    {
        return op == 66 || op == 67 || op == 68 || op == 69 || op == 70 || op == 72 || op == 74 || op == 76 || op == 77 || op == 82 || op == 83;
    }

    bool DecodeShader(const DWORD* bytecode, DecodedShader& out, std::vector<DWORD>& copy)
    {
        out = DecodedShader();
        if (!bytecode) return false;

        DWORD version = bytecode[0];
        out.isVertexShader = (version >> 16) == 0xFFFE;
        out.major = (version >> 8) & 0xFF;
        out.minor = version & 0xFF;

        // Comments and constants can hold the end token, the stream is walked one instruction at a time
        // Shader Model 1 instruction tokens have no length but all their parameter tokens have bit 31 set
        size_t length = 1;
        while (length < 262144)
        {
            DWORD token = bytecode[length];
            if (token == 0x0000FFFF)
            {
                length++;
                break;
            }

            UINT op = token & 0xFFFF;
            if (op == 0xFFFE)
            {
                length += 1 + ((token >> 16) & 0x7FFF);
            }
            else if (out.major >= 2)
            {
                length += 1 + ((token >> 24) & 0xF);
            }
            else if (op == 81)
            {
                length += 6;
            }
            else
            {
                for (length++; bytecode[length] & 0x80000000; length++) {}
            }
        }

        copy.assign(bytecode, bytecode + length);

        // FNV-1a hash of the bytecode
        UINT64 hash = 0xCBF29CE484222325ull;
        const uint8_t* bytes = reinterpret_cast<const uint8_t*>(copy.data());
        for (size_t i = 0; i < copy.size() * 4; i++)
        {
            hash = (hash ^ bytes[i]) * 0x100000001B3ull;
        }

        out.hash = hash;

        if (out.major > 3 || (!out.isVertexShader && out.major < 1))
        {
            char text[64];
            snprintf(text, sizeof(text), "unsupported shader model %s_%u_%u", out.isVertexShader ? "vs" : "ps", out.major, out.minor);
            out.error = text;
            return false;
        }

        int tableConstant = -1;
        size_t i = 1;
        while (i < copy.size())
        {
            DWORD token = copy[i];
            UINT op = token & 0xFFFF;
            if (op == 0xFFFF) break;
            if (op == 0xFFFE)
            {
                size_t length = std::min<size_t>((token >> 16) & 0x7FFF, copy.size() - i - 1);
                tableConstant = std::max(tableConstant, LastTableConstant(copy.data() + i + 1, length));
                i += 1 + ((token >> 16) & 0x7FFF);
                continue;
            }

            if (token & 0x10000000)
            {
                out.error = "predicated instruction not supported";
                return false;
            }

            UINT dstOperands, srcOperands;
            OpcodeOperands(op, dstOperands, srcOperands);
            size_t operands;
            if (out.major >= 2)
            {
                operands = (token >> 24) & 0xF;
            }
            else
            {
                if (op == 66)
                {
                    dstOperands = 1;
                    srcOperands = (!out.isVertexShader && out.minor == 4) ? 1 : 0;
                }

                if (op == 64 && !out.isVertexShader && out.minor == 4)
                {
                    srcOperands = 1;
                }

                operands = dstOperands + srcOperands + (op == 31 ? 1 : 0) + (op == 81 || op == 48 ? 4 : op == 47 ? 1 : 0);
            }

            if (i + 1 + operands > copy.size())
            {
                out.error = "truncated bytecode";
                return false;
            }

            const DWORD* params = &copy[i + 1];
            i += 1 + operands;

            ShaderInstruction ins = {};
            ins.opcode = op;
            ins.control = (token >> 16) & 0xFF;

            auto decodeDst = [&](DWORD dstToken)
            {
                ins.hasDst = true;
                ins.dstType = RegType(dstToken);
                ins.dstNum = dstToken & 0x7FF;
                UINT mask = (dstToken >> 16) & 0xF;
                ins.dstMask = mask ? mask : 0xF;
                ins.dstMod = (dstToken >> 20) & 0xF;
                ins.dstShift = (dstToken >> 24) & 0xF;
            };

            if (op == 31)
            {
                ins.dclUsage = params[0] & 0x1F;
                ins.dclIndex = (params[0] >> 16) & 0xF;
                ins.dclTexType = (params[0] >> 27) & 0xF;
                decodeDst(params[1]);
            }
            else if (op == 81 || op == 48 || op == 47)
            {
                decodeDst(params[0]);
                memcpy(ins.defValues, &params[1], op == 47 ? sizeof(DWORD) : sizeof(float) * 4);
            }
            else
            {
                size_t k = 0;
                if (dstOperands && operands)
                {
                    decodeDst(params[0]);
                    k = 1;
                    if (out.major == 3 && ((params[0] >> 13) & 1))
                    {
                        out.error = "relative destination not supported";
                        return false;
                    }
                }

                while (k < operands && ins.srcCount < 4)
                {
                    DWORD srcToken = params[k++];
                    ShaderInstruction::Source& src = ins.src[ins.srcCount++];
                    src.type = RegType(srcToken);
                    src.num = srcToken & 0x7FF;
                    for (UINT j = 0; j < 4; j++)
                    {
                        src.swizzle[j] = ((srcToken >> 16) >> (2 * j)) & 3;
                    }

                    src.modifier = (srcToken >> 24) & 0xF;
                    if ((srcToken >> 13) & 1)
                    {
                        src.isRelative = true;
                        if (out.major >= 2 && k < operands)
                        {
                            DWORD relativeToken = params[k++];
                            src.relComponent = (relativeToken >> 16) & 3;
                            src.relType = RegType(relativeToken);
                        }
                    }
                }
            }

            out.instructions.push_back(ins);
        }

        bool hasRelativeAddressing = false;
        std::bitset<256> defined;
        std::bitset<16> definedIntegers, definedBooleans;
        for (const ShaderInstruction& ins : out.instructions)
        {
            if (ins.opcode == 81)
            {
                defined.set(ins.dstNum & 255);
            }
            else if (ins.opcode == 48)
            {
                definedIntegers.set(ins.dstNum & 15);
            }
            else if (ins.opcode == 47)
            {
                definedBooleans.set(ins.dstNum & 15);
            }
        }

        for (const ShaderInstruction& ins : out.instructions)
        {
            if (ins.opcode == 31)
            {
                if (ins.dstType == REG_SAMPLER && ins.dstNum < MaxSamplers)
                {
                    out.samplerTypes[ins.dstNum] = ins.dclTexType;
                    out.samplerMask |= 1u << ins.dstNum;
                }
                else if (ins.dstType == REG_INPUT && (out.isVertexShader || out.major == 3))
                {
                    out.inputs.push_back({ ins.dstNum, ins.dclUsage, ins.dclIndex, ins.dstMask });
                }
                else if (out.isVertexShader && ins.dstType == REG_TEXCRDOUT)
                {
                    out.outputs.push_back({ ins.dstNum, ins.dclUsage, ins.dclIndex, ins.dstMask });
                }

                continue;
            }

            if (!out.isVertexShader && out.major == 1 && SamplesStage(ins.opcode) && ins.dstNum < MaxSamplers)
            {
                out.samplerMask |= 1u << ins.dstNum;
            }

            if (!out.isVertexShader && out.major == 1 && (ins.opcode == 67 || ins.opcode == 68 || ins.opcode == 89))
            {
                out.usesBumpStates = true;
            }

            for (UINT s = 0; s < ins.srcCount; s++)
            {
                const ShaderInstruction::Source& src = ins.src[s];
                if ((src.type == REG_CONSTINT && !definedIntegers.test(src.num & 15)) || (src.type == REG_CONSTBOOL && !definedBooleans.test(src.num & 15)))
                {
                    out.usesIntegerConstants = true;
                }

                if (src.type != REG_CONST) continue;
                if (src.isRelative)
                {
                    hasRelativeAddressing = true;
                }

                int last = (int)src.num;
                if (ins.opcode >= 20 && ins.opcode <= 24 && s == 1)
                {
                    last += 3;
                }

                if (!defined.test(src.num & 255) || src.isRelative)
                {
                    out.maxConstant = std::max(out.maxConstant, last);
                }
            }
        }

        // Relative addressing can read up to the end of the constant table, or any register without a table
        int registers = (int)(out.isVertexShader ? MaxVSConstants : MaxPSConstants);
        if (hasRelativeAddressing)
        {
            out.maxConstant = tableConstant >= 0 ? std::min(std::max(out.maxConstant, tableConstant), registers - 1) : registers - 1;
            for (const ShaderInstruction& ins : out.instructions)
            {
                if (ins.opcode == 81 && (int)ins.dstNum <= out.maxConstant)
                {
                    DecodedShader::Constant constant = { ins.dstNum };
                    memcpy(constant.values, ins.defValues, sizeof(constant.values));
                    out.relativeDefines.push_back(constant);
                }
            }
        }

        out.hasExtraConstants = out.usesIntegerConstants || out.usesBumpStates || !out.relativeDefines.empty();
        return true;
    }

    // ========================
    // HLSL Emitter
    // ========================

    static const char* const s_commonHlsl =
        "cbuffer D3D9FixedFunction : register(b2)\n"
        "{\n"
        "    float4 ff_clipPlanes[6];\n"
        "    float4 ff_clipEnable[2];\n"
        "    float4 ff_alphaTest;\n"
        "    float4 ff_fog;\n"
        "    float4 ff_fogColor;\n"
        "    float4 ff_textureFactor;\n"
        "    float4 ff_stage[2];\n"
        "    float4 ff_stageArgs[2];\n"
        "    float4 ff_viewport;\n"
        "    float4 ff_worldViewProj[4];\n"
        "    float4 ff_blit;\n"
        "};\n"
        "struct INTERSTAGE\n"
        "{\n"
        "    float4 pos : SV_Position;\n"
        "    float4 d0 : COLOR0;\n"
        "    float4 d1 : COLOR1;\n"
        "    float4 t0 : TEXCOORD0;\n"
        "    float4 t1 : TEXCOORD1;\n"
        "    float4 t2 : TEXCOORD2;\n"
        "    float4 t3 : TEXCOORD3;\n"
        "    float4 t4 : TEXCOORD4;\n"
        "    float4 t5 : TEXCOORD5;\n"
        "    float4 t6 : TEXCOORD6;\n"
        "    float4 t7 : TEXCOORD7;\n"
        "    float4 eye : TEXCOORD8;\n"
        "#ifdef D3D9_COORDINATES_8_9\n"
        "    float4 t8 : TEXCOORD9;\n"
        "    float4 t9 : TEXCOORD10;\n"
        "#endif\n"
        "};\n"
        "float4 d3d9_cmp(float4 a, float4 b, float4 c) { return float4(a.x >= 0 ? b.x : c.x, a.y >= 0 ? b.y : c.y, a.z >= 0 ? b.z : c.z, a.w >= 0 ? b.w : c.w); }\n"
        "float4 d3d9_cnd(float4 a, float4 b, float4 c) { return float4(a.x > 0.5 ? b.x : c.x, a.y > 0.5 ? b.y : c.y, a.z > 0.5 ? b.z : c.z, a.w > 0.5 ? b.w : c.w); }\n"
        "float4 d3d9_lit(float4 s) { float d = max(s.x, 0.0); float sp = (s.x > 0.0 && s.y > 0.0) ? pow(s.y, clamp(s.w, -127.9961, 127.9961)) : 0.0; return float4(1.0, d, sp, 1.0); }\n"
        "void d3d9_finish_vertex(inout INTERSTAGE o)\n"
        "{\n"
        "#ifndef D3D9_SHADER_MODEL_3\n"
        "    o.d0 = saturate(o.d0);\n"
        "    o.d1 = saturate(o.d1);\n"
        "#endif\n"
        "    o.eye = o.pos;\n"
        // D3D12 pixel centers are half a pixel further than in D3D9
        // Moving the viewport instead leaves samples of the first row and column empty
        "    precise float4 pos = o.pos;\n"
        "    pos.xy += float2(ff_viewport.z, -ff_viewport.w) * pos.w;\n"
        "    o.pos = pos;\n"
        "}\n"
        // D3D9 runs the alpha test and table fog after the pixel shader
        "float4 d3d9_finish_pixel(float4 color, INTERSTAGE i)\n"
        "{\n"
        // Shader clip planes are in clip space, testing them per pixel keeps the same pixels as clipping
        // It also works with compilers without SV_ClipDistance, like the one in Wine
        "#ifdef D3D9_CLIP_PLANES\n"
        "    float4 c0 = float4(dot(i.eye, ff_clipPlanes[0]), dot(i.eye, ff_clipPlanes[1]), dot(i.eye, ff_clipPlanes[2]), dot(i.eye, ff_clipPlanes[3]));\n"
        "    float2 c1 = float2(dot(i.eye, ff_clipPlanes[4]), dot(i.eye, ff_clipPlanes[5]));\n"
        "    if (any(ff_clipEnable[0] != 0 && c0 < 0) || any(ff_clipEnable[1].xy != 0 && c1 < 0)) discard;\n"
        "#endif\n"
        "#ifdef D3D9_ALPHA_TEST\n"
        "    float a = round(saturate(color.a) * 255.0);\n"
        "    float r = ff_alphaTest.z;\n"
        "    int f = (int)ff_alphaTest.y;\n"
        "    bool passed = f == 8 || (f == 2 && a < r) || (f == 3 && a == r) || (f == 4 && a <= r) || (f == 5 && a > r) || (f == 6 && a != r) || (f == 7 && a >= r);\n"
        "    if (!passed) discard;\n"
        "#endif\n"
        // ps_3_0 has no fixed-function fog
        "#ifndef D3D9_SHADER_MODEL_3\n"
        "    if (ff_fog.x != 0)\n"
        "    {\n"
        "        float f = saturate((ff_fog.z - i.eye.w) * ff_fog.w);\n"
        "        color.rgb = lerp(ff_fogColor.rgb, color.rgb, f);\n"
        "    }\n"
        "#endif\n"
        "    return color;\n"
        "}\n";

    const char* UsageSemantic(UINT usage)
    {
        static const char* const names[] = { "POSITION", "BLENDWEIGHT", "BLENDINDICES", "NORMAL", "PSIZE", "TEXCOORD", "TANGENT", "BINORMAL", "TESSFACTOR", "POSITIONT", "COLOR", "FOG", "DEPTH", "SAMPLE" };
        return usage < 14 ? names[usage] : "TEXCOORD";
    }

    static std::string InterstageMember(const DecodedShader::Input& input)
    {
        if (input.usage == D3DDECLUSAGE_POSITION && input.index == 0) return "pos";
        if (input.usage == D3DDECLUSAGE_COLOR && input.index < 2) return "d" + std::to_string(input.index);
        if (input.usage == D3DDECLUSAGE_TEXCOORD && input.index < 10) return "t" + std::to_string(input.index);

        return "";
    }

    static std::string MaskText(UINT mask)
    {
        std::string text;
        for (UINT c = 0; c < 4; c++)
        {
            if (mask & (1u << c))
            {
                text += "xyzw"[c];
            }
        }

        return text;
    }

    class Emitter
    {
    public:
        Emitter(const DecodedShader& shader, const UINT* samplerTypes) : m_shader(shader)
        {
            for (UINT i = 0; i < MaxSamplers; i++)
            {
                m_samplerTypes[i] = shader.samplerTypes[i] ? shader.samplerTypes[i] : (samplerTypes && samplerTypes[i] ? samplerTypes[i] : 2);
            }

            for (const ShaderInstruction& ins : shader.instructions)
            {
                if (ins.opcode == 81)
                {
                    m_defined.insert(ins.dstNum);
                }
                else if (ins.opcode == 48)
                {
                    m_definedIntegers.insert(ins.dstNum);
                }
                else if (ins.opcode == 47)
                {
                    m_definedBooleans.insert(ins.dstNum);
                }
            }
        }

        bool Emit(std::string& body, size_t first = 0)
        {
            char line[1024];
            for (size_t index = first; index < m_shader.instructions.size(); index++)
            {
                const ShaderInstruction& ins = m_shader.instructions[index];
                UINT op = ins.opcode;
                if (op == 31 || op == 81 || op == 47 || op == 48 || op == 0 || op == 0xFFFD) continue;

                // The first ret ends the main program or a subroutine, the subroutines follow the main program
                if (op == 28 || op == 30) break;

                if ((op >= 25 && op <= 29) || (op >= 38 && op <= 45))
                {
                    if (!FlowControl(ins, body)) return false;
                    continue;
                }

                if (ins.hasDst && ins.dstType == REG_TEMP)
                {
                    m_temps.insert(ins.dstNum);
                }

                std::string args[4];
                for (UINT s = 0; s < ins.srcCount; s++)
                {
                    args[s] = Source(ins.src[s]);
                }

                if (!m_error.empty()) return false;

                std::string expr;

                // mov to a0 rounds down in vs_1_1, mova rounds to the nearest in vs_2_0
                if (m_shader.isVertexShader && ins.hasDst && ins.dstType == REG_ADDRTEX && (op == 1 || op == 46))
                {
                    m_usesA0 = true;
                    for (UINT c = 0; c < 4; c++)
                    {
                        if (!(ins.dstMask & (1u << c))) continue;

                        snprintf(line, sizeof(line), "    a0.%c = (int)floor((%s).%c%s);\n", "xyzw"[c], args[0].c_str(), "xyzw"[c], op == 46 ? " + 0.5" : "");
                        body += line;
                    }

                    continue;
                }

                switch (op)
                {
                    case 1: expr = args[0]; break;
                    case 2: expr = "(" + args[0] + " + " + args[1] + ")"; break;
                    case 3: expr = "(" + args[0] + " - " + args[1] + ")"; break;
                    case 4: expr = "(" + args[0] + " * " + args[1] + " + " + args[2] + ")"; break;
                    case 5: expr = "(" + args[0] + " * " + args[1] + ")"; break;
                    case 6: expr = Finite("(1.0 / (" + args[0] + ").xxxx)"); break;
                    case 7: expr = InverseRoot("abs((" + args[0] + ").xxxx)"); break;
                    case 8: expr = "dot((" + args[0] + ").xyz, (" + args[1] + ").xyz).xxxx"; break;
                    case 9: expr = "dot(" + args[0] + ", " + args[1] + ").xxxx"; break;
                    case 10: expr = "min(" + args[0] + ", " + args[1] + ")"; break;
                    case 11: expr = "max(" + args[0] + ", " + args[1] + ")"; break;
                    case 12: expr = "(1.0 - step(" + args[1] + ", " + args[0] + "))"; break;
                    case 13: expr = "step(" + args[1] + ", " + args[0] + ")"; break;
                    case 14: expr = Finite("exp2((" + args[0] + ").xxxx)"); break;
                    case 15: expr = Finite("log2(abs((" + args[0] + ").xxxx))"); break;

                    // expp of vs_1_x writes 2^floor, the fraction, 2^x and 1
                    case 78:
                    {
                        std::string s = "(" + args[0] + ").x";
                        expr = m_shader.major == 1 ? "float4(exp2(floor(" + s + ")), frac(" + s + "), exp2(" + s + "), 1.0)" : Finite("exp2((" + args[0] + ").xxxx)");
                        break;
                    }

                    // logp of vs_1_x writes the exponent, the mantissa, log2 and 1
                    // logp of 0 gives -FLT_MAX, 1, -FLT_MAX and 1
                    case 79:
                    {
                        std::string s = "abs((" + args[0] + ").x)";
                        expr = m_shader.major == 1 ? "(" + s + " == 0.0 ? float4(-3.402823466e+38, 1.0, -3.402823466e+38, 1.0) : float4(floor(log2(" + s + ")), " + s +
                            " / exp2(floor(log2(" + s + "))), log2(" + s + "), 1.0))" : Finite("log2(abs((" + args[0] + ").xxxx))");
                        break;
                    }
                    case 16: expr = "d3d9_lit(" + args[0] + ")"; break;
                    case 17: expr = "float4(1.0, (" + args[0] + ").y * (" + args[1] + ").y, (" + args[0] + ").z, (" + args[1] + ").w)"; break;
                    case 18: expr = "lerp(" + args[2] + ", " + args[1] + ", " + args[0] + ")"; break;
                    case 19: expr = "frac(" + args[0] + ")"; break;
                    case 20: case 21: case 22: case 23: case 24:
                    {
                        UINT rows = op == 20 ? 4 : op == 21 ? 3 : op == 22 ? 4 : op == 23 ? 3 : 2;
                        const char* comps = (op == 20 || op == 21) ? "xyzw" : "xyz";
                        expr = "float4(";
                        for (UINT row = 0; row < 4; row++)
                        {
                            if (row)
                            {
                                expr += ", ";
                            }

                            if (row < rows)
                            {
                                expr += std::string("dot((") + args[0] + ")." + comps + ", " + ConstantRow(ins.src[1], row) + "." + comps + ")";
                            }
                            else
                            {
                                expr += "0.0";
                            }
                        }

                        expr += ")";
                        break;
                    }

                    // D3D9 gives 1 for a power of 0, log and exp give NaN when the base is 0 too
                    case 32: expr = "((" + args[1] + ").x == 0.0 ? 1.0 : " + Finite("pow(abs((" + args[0] + ").x), (" + args[1] + ").x)") + ").xxxx"; break;
                    case 33: expr = "float4(cross((" + args[0] + ").xyz, (" + args[1] + ").xyz), 0.0)"; break;
                    case 34: expr = "sign(" + args[0] + ")"; break;
                    case 35: expr = "abs(" + args[0] + ")"; break;
                    case 36: expr = "(" + args[0] + " * " + InverseRoot("dot((" + args[0] + ").xyz, (" + args[0] + ").xyz)") + ")"; break;
                    case 37: expr = "float4(cos((" + args[0] + ").x), sin((" + args[0] + ").x), 0.0, 0.0)"; break;
                    case 65:
                        snprintf(line, sizeof(line), "    clip(%s%s);\n", Register(ins.dstType, ins.dstNum).c_str(), m_shader.major < 2 ? ".xyz" : "");
                        body += line;
                        continue;
                    case 66:
                    {
                        UINT sampler, kind;
                        std::string coordinates;
                        if (m_shader.major >= 2)
                        {
                            sampler = ins.src[1].num;
                            coordinates = args[0];
                            kind = ins.control & 3;
                        }
                        else
                        {
                            sampler = ins.dstNum;
                            coordinates = ins.srcCount ? args[0] : Projected(ins.dstNum, Register(REG_ADDRTEX, ins.dstNum) + ".xyzw");
                            kind = 0;
                        }

                        expr = Sample(sampler, coordinates, kind);
                        break;
                    }

                    // ps_1_x texture address instructions sample the stage of their destination register
                    // texbem and texbeml add the bump matrix times the source red and green to the coordinates
                    case 67: case 68:
                    {
                        std::string coordinates = Projected(ins.dstNum, Register(REG_ADDRTEX, ins.dstNum));
                        snprintf(line, sizeof(line), "float4(%s.xy + bumpMatrix[%u].xy * (%s).x + bumpMatrix[%u].zw * (%s).y, %s.zw)", coordinates.c_str(), ins.dstNum, args[0].c_str(),
                            ins.dstNum, args[0].c_str(), coordinates.c_str());
                        expr = Sample(ins.dstNum, line, 0);
                        if (op == 68)
                        {
                            snprintf(line, sizeof(line), "(%s * float4(saturate((%s).z * bumpLuminance[%u].x + bumpLuminance[%u].y).xxx, 1.0))", expr.c_str(), args[0].c_str(), ins.dstNum, ins.dstNum);
                            expr = line;
                        }

                        break;
                    }

                    // texreg2ar, texreg2gb and texreg2rgb sample at color components of the source
                    case 69: case 70: case 82:
                        expr = Sample(ins.dstNum, "float4((" + args[0] + ")." + (op == 69 ? "wx, 0.0" : op == 70 ? "yz, 0.0" : "xyz") + ", 0.0)", 0);
                        break;

                    // The pad instructions keep their row's dot product in x for the one that ends the matrix
                    case 71: case 73:
                    {
                        std::string row = Register(REG_ADDRTEX, ins.dstNum);
                        snprintf(line, sizeof(line), "    %s.x = dot(%s.xyz, (%s).xyz);\n", row.c_str(), row.c_str(), args[0].c_str());
                        body += line;
                        continue;
                    }
                    case 72: case 84:
                    {
                        std::string coordinates = MatrixProduct(ins, 2, args[0]);
                        if (op == 72)
                        {
                            expr = Sample(ins.dstNum, "float4(" + coordinates + ", 0.0, 0.0)", 0);
                            break;
                        }

                        // texm3x2depth gives the pixel depth from the two rows, 1 when the second is 0
                        std::string row = Register(REG_ADDRTEX, ins.dstNum);
                        snprintf(line, sizeof(line), "    %s.xy = %s;\n    oDepth = %s.y == 0.0 ? 1.0 : saturate(%s.x / %s.y);\n", row.c_str(), coordinates.c_str(), row.c_str(), row.c_str(), row.c_str());
                        body += line;
                        m_writesDepth = true;
                        continue;
                    }
                    case 74: expr = Sample(ins.dstNum, "float4(" + MatrixProduct(ins, 3, args[0]) + ", 0.0)", 0); break;
                    case 86: expr = "float4(" + MatrixProduct(ins, 3, args[0]) + ", 1.0)"; break;

                    // texm3x3spec and texm3x3vspec reflect the eye vector around the normal the matrix gives
                    // The eye vector is a constant, or the w of the three rows for vspec
                    case 76: case 77:
                    {
                        std::string row = Register(REG_ADDRTEX, ins.dstNum);
                        std::string eye = op == 76 ? "(" + args[1] + ").xyz" : "float3(" + Register(REG_ADDRTEX, ins.dstNum - 2) + ".w, " + Register(REG_ADDRTEX, ins.dstNum - 1) + ".w, " + row + ".w)";
                        snprintf(line, sizeof(line), "    %s.xyz = %s;\n", row.c_str(), MatrixProduct(ins, 3, args[0]).c_str());
                        body += line;
                        snprintf(line, sizeof(line), "float4(2.0 * %s.xyz * dot(%s.xyz, %s) / dot(%s.xyz, %s.xyz) - %s, 0.0)", row.c_str(), row.c_str(), eye.c_str(), row.c_str(), row.c_str(), eye.c_str());
                        expr = Sample(ins.dstNum, line, 0);
                        break;
                    }
                    case 83: expr = Sample(ins.dstNum, "float4(dot(" + Register(REG_ADDRTEX, ins.dstNum) + ".xyz, (" + args[0] + ").xyz), 0.0, 0.0, 0.0)", 0); break;
                    case 85: expr = "dot(" + Register(REG_ADDRTEX, ins.dstNum) + ".xyz, (" + args[0] + ").xyz).xxxx"; break;

                    // texdepth of ps_1_4 gives the pixel depth from r5
                    case 87:
                    {
                        std::string value = Register(ins.dstType, ins.dstNum);
                        snprintf(line, sizeof(line), "    oDepth = %s.y == 0.0 ? 1.0 : saturate(%s.x / min(%s.y, 1.0));\n", value.c_str(), value.c_str(), value.c_str());
                        body += line;
                        m_writesDepth = true;
                        continue;
                    }

                    // bem of ps_1_4 adds the bump matrix of its stage times the second source to the first
                    case 89:
                        snprintf(line, sizeof(line), "float4((%s).xy + bumpMatrix[%u].xy * (%s).x + bumpMatrix[%u].zw * (%s).y, 0.0, 0.0)", args[0].c_str(), ins.dstNum, args[1].c_str(), ins.dstNum, args[1].c_str());
                        expr = line;
                        break;

                    // texcrd of ps_1_4 copies its source
                    // texcoord of ps_1_1 to 1_3 copies its own texture coordinate saturated
                    case 64:
                        expr = ins.srcCount ? args[0] : "saturate(" + Register(REG_ADDRTEX, ins.dstNum) + ".xyzw)";
                        break;
                    case 80:
                        if (m_shader.major == 1 && m_shader.minor < 4)
                        {
                            expr = "d3d9_cnd((" + args[0] + ").wwww, " + args[1] + ", " + args[2] + ")";
                        }
                        else
                        {
                            expr = "d3d9_cnd(" + args[0] + ", " + args[1] + ", " + args[2] + ")";
                        }

                        break;
                    case 88: expr = "d3d9_cmp(" + args[0] + ", " + args[1] + ", " + args[2] + ")"; break;
                    case 90: expr = "(dot((" + args[0] + ").xy, (" + args[1] + ").xy) + (" + args[2] + ").x).xxxx"; break;
                    case 91: expr = "ddx(" + args[0] + ")"; break;
                    case 92: expr = "ddy(" + args[0] + ")"; break;
                    case 93: expr = Sample(ins.src[1].num, args[0], 4, args[2], args[3]); break;
                    case 95: expr = Sample(ins.src[1].num, args[0], 3); break;
                    default:
                        snprintf(line, sizeof(line), "opcode %u not supported", op);
                        m_error = line;
                        return false;
                }

                if (!ins.hasDst)
                {
                    m_error = "instruction without destination";
                    return false;
                }

                switch (ins.dstShift)
                {
                    case 1: expr = "(" + expr + " * 2.0)"; break;
                    case 2: expr = "(" + expr + " * 4.0)"; break;
                    case 3: expr = "(" + expr + " * 8.0)"; break;
                    case 15: expr = "(" + expr + " * 0.5)"; break;
                    case 14: expr = "(" + expr + " * 0.25)"; break;
                    case 13: expr = "(" + expr + " * 0.125)"; break;
                }

                if (ins.dstMod & 1)
                {
                    expr = "saturate(" + expr + ")";
                }

                std::string target = Register(ins.dstType, ins.dstNum);
                if (!m_error.empty()) return false;
                if (target == "oFog" || target == "oPts" || target == "oDepth")
                {
                    body += "    " + target + " = (" + expr + ").x;\n";
                }
                else
                {
                    std::string mask = MaskText(ins.dstMask);
                    body += "    " + target + "." + mask + " = (" + expr + ")." + mask + ";\n";
                }
            }

            return true;
        }

        std::string Register(UINT type, UINT num)
        {
            char text[32];
            switch (type)
            {
                case REG_TEMP: snprintf(text, sizeof(text), "r%u", num); return text;
                case REG_INPUT: snprintf(text, sizeof(text), "v%u", num); return text;
                case REG_CONST:
                    if (m_defined.count(num)) { snprintf(text, sizeof(text), "k%u", num); return text; }
                    snprintf(text, sizeof(text), "c[%u]", num);

                    // D3D9 hardware clamps the constants of ps_1_x to [-1, 1]
                    if (!m_shader.isVertexShader && m_shader.major == 1) return std::string("clamp(") + text + ", -1.0, 1.0)";
                    return text;
                case REG_CONSTINT:
                    if (m_definedIntegers.count(num)) { snprintf(text, sizeof(text), "ki%u", num); return text; }
                    snprintf(text, sizeof(text), "i[%u]", num);
                    return text;
                case REG_CONSTBOOL:
                    if (m_definedBooleans.count(num)) { snprintf(text, sizeof(text), "kb%u", num); return text; }
                    snprintf(text, sizeof(text), "b[%u].%c", num >> 2, "xyzw"[num & 3]);
                    return text;
                case REG_ADDRTEX:
                    if (m_shader.isVertexShader) { m_usesA0 = true; return "a0"; }
                    snprintf(text, sizeof(text), "t%u", num);
                    return text;
                case REG_RASTOUT: return num == 0 ? "oPos" : num == 1 ? "oFog" : "oPts";
                case REG_ATTROUT: snprintf(text, sizeof(text), "oD%u", num); return text;
                case REG_TEXCRDOUT: snprintf(text, sizeof(text), m_shader.major == 3 ? "o%u" : "oT%u", num); return text;
                case REG_COLOROUT: snprintf(text, sizeof(text), "oC%u", num); m_colorOutputs |= 1u << num; return text;
                case REG_DEPTHOUT: m_writesDepth = true; return "oDepth";
                case REG_SAMPLER: snprintf(text, sizeof(text), "s%u", num); return text;
            }

            snprintf(text, sizeof(text), "register type %u not supported", type);
            m_error = text;
            return "r0";
        }

        std::string Source(const ShaderInstruction::Source& s)
        {
            std::string base;
            if (s.isRelative && s.type == REG_CONST)
            {
                base = RelativeConstant(s, s.num);
            }
            else if (s.isRelative && s.type == REG_INPUT)
            {
                base = RelativeInput(s);
            }
            else
            {
                base = Register(s.type, s.num);
            }

            if (base == "oFog" || base == "oPts")
            {
                base += ".xxxx";
            }

            std::string swizzle;
            for (UINT c = 0; c < 4; c++)
            {
                swizzle += "xyzw"[s.swizzle[c]];
            }

            std::string expr = base + "." + swizzle;
            switch (s.modifier)
            {
                case 1: expr = "(-" + expr + ")"; break;
                case 2: expr = "(" + expr + " - 0.5)"; break;
                case 3: expr = "(-(" + expr + " - 0.5))"; break;
                case 4: expr = "(2.0 * " + expr + " - 1.0)"; break;
                case 5: expr = "(-(2.0 * " + expr + " - 1.0))"; break;
                case 6: expr = "(1.0 - " + expr + ")"; break;
                case 7: expr = "(2.0 * " + expr + ")"; break;
                case 8: expr = "(-(2.0 * " + expr + "))"; break;
                case 9: expr = "(" + expr + " / (" + base + ").z)"; break;
                case 10: expr = "(" + expr + " / (" + base + ").w)"; break;
                case 11: expr = "abs(" + expr + ")"; break;
                case 12: expr = "(-abs(" + expr + "))"; break;
            }

            return expr;
        }

        std::string ConstantRow(const ShaderInstruction::Source& s, UINT row)
        {
            if (s.isRelative) return RelativeConstant(s, s.num + row);

            return Register(s.type, s.num + row);
        }

        // The index is a0 or the counter of the innermost loop
        // A loop counter stays inside the uploaded constants, root constant buffers have no bounds checking
        std::string RelativeConstant(const ShaderInstruction::Source& s, UINT num)
        {
            char text[64];
            if (s.relType == REG_LOOP)
            {
                if (m_counters.empty())
                {
                    m_error = "aL outside of a loop";
                    return "c[0]";
                }

                snprintf(text, sizeof(text), "c[clamp(aL%u + %u, 0, %d)]", m_counters.back(), num, m_shader.maxConstant);
                return text;
            }

            m_usesA0 = true;
            snprintf(text, sizeof(text), "c[a0.%c + %u]", "xyzw"[s.relComponent], num);
            return text;
        }

        // ps_3_0 can only index its inputs with the loop counter
        std::string RelativeInput(const ShaderInstruction::Source& s)
        {
            if (m_shader.isVertexShader || s.relType != REG_LOOP || m_counters.empty())
            {
                m_error = "relative input not supported";
                return "v0";
            }

            m_usesInputArray = true;
            char text[64];
            snprintf(text, sizeof(text), "inputs[clamp(aL%u + %u, 0, 9)]", m_counters.back(), s.num);
            return text;
        }

        std::string Finite(const std::string& expression)
        {
            return m_shader.major == 3 ? "clamp(" + expression + ", -1e+38, 1e+38)" : expression;
        }

        std::string InverseRoot(const std::string& value)
        {
            return m_shader.major == 3 ? Finite("1.0 / sqrt(" + value + ")") : "rsqrt(" + value + ")";
        }

        // ps_1_1 to 1_3 divide the coordinates of a projected stage by the component the variant gives
        // Cube maps are never divided, texbem only divides its own coordinates and not the displacement
        std::string Projected(UINT stage, const std::string& coordinates)
        {
            UINT divisor = stage < 4 ? (m_projectedStages >> (stage * 2)) & 3 : 0;
            if (!divisor || m_samplerTypes[stage] == 3) return coordinates;

            return "(" + coordinates + " / " + Register(REG_ADDRTEX, stage) + "." + "xyzw"[divisor] + ")";
        }

        // The rows of a ps_1_x texture matrix are the coordinates of the destination stage and those before
        // The pad instructions left their dot products in x
        std::string MatrixProduct(const ShaderInstruction& ins, UINT rows, const std::string& source)
        {
            if (ins.dstNum + 1 < rows)
            {
                m_error = "texture matrix without its rows";
                return "0.0";
            }

            std::string text = rows == 3 ? "float3(" : "float2(";
            for (UINT row = rows - 1; row > 0; row--)
            {
                text += Register(REG_ADDRTEX, ins.dstNum - row) + ".x, ";
            }

            return text + "dot(" + Register(REG_ADDRTEX, ins.dstNum) + ".xyz, (" + source + ").xyz))";
        }

        bool FlowControl(const ShaderInstruction& ins, std::string& body)
        {
            char line[512];
            UINT op = ins.opcode;
            switch (op)
            {
                // loop sets aL to i#.y and adds i#.z after each of the i#.x iterations, rep only counts
                case 27: case 38:
                {
                    const ShaderInstruction::Source& count = ins.src[op == 27 ? 1 : 0];
                    std::string integers = Register(count.type, count.num);
                    UINT id = m_loopCount++;
                    if (op == 27)
                    {
                        snprintf(line, sizeof(line), "    int aL%u = %s.y;\n", id, integers.c_str());
                        body += line;
                        m_counters.push_back(id);
                        snprintf(line, sizeof(line), "    aL%u += %s.z;\n", id, integers.c_str());
                        m_loopSteps.push_back(line);
                    }
                    else
                    {
                        m_loopSteps.push_back(std::string());
                    }

                    // The compiler can't unroll a loop that samples with a count from the constants
                    // D3D9 hardware doesn't either
                    snprintf(line, sizeof(line), "    [loop]\n    for (int n%u = 0; n%u < %s.x; n%u++)\n    {\n", id, id, integers.c_str(), id);
                    body += line;
                    break;
                }
                case 29: case 39:
                {
                    bool isLoop = op == 29;
                    if (m_loopSteps.empty() || m_loopSteps.back().empty() == isLoop)
                    {
                        m_error = "loop end without its start";
                        return false;
                    }

                    body += m_loopSteps.back() + "    }\n";
                    m_loopSteps.pop_back();
                    if (isLoop)
                    {
                        m_counters.pop_back();
                    }

                    break;
                }
                case 40: body += "    if (" + Condition(ins.src[0]) + ")\n    {\n"; break;
                case 41: body += "    if (" + Comparison(ins) + ")\n    {\n"; break;
                case 42: body += "    }\n    else\n    {\n"; break;
                case 43: body += "    }\n"; break;
                case 44: body += "    break;\n"; break;
                case 45: body += "    if (" + Comparison(ins) + ") break;\n"; break;

                // call and callnz emit the subroutine in place, D3D9 allows 4 nested calls and no recursion
                // Every call copies the subroutine, the copies are capped before they fill the address space
                case 25: case 26:
                {
                    size_t label = 0;
                    while (label < m_shader.instructions.size() && (m_shader.instructions[label].opcode != 30 || m_shader.instructions[label].src[0].num != ins.src[0].num))
                    {
                        label++;
                    }

                    if (label == m_shader.instructions.size() || m_callDepth >= 4)
                    {
                        m_error = label == m_shader.instructions.size() ? "call without its label" : "calls nested too deeply";
                        return false;
                    }

                    if (op == 26)
                    {
                        body += "    if (" + Condition(ins.src[1]) + ")\n    {\n";
                    }

                    m_callDepth++;
                    bool isEmitted = Emit(body, label + 1);
                    m_callDepth--;
                    if (!isEmitted) return false;
                    if (body.size() > 1024 * 1024)
                    {
                        m_error = "subroutines called too often";
                        return false;
                    }

                    if (op == 26)
                    {
                        body += "    }\n";
                    }

                    break;
                }
            }

            return m_error.empty();
        }

        // A boolean constant, D3DSPSM_NOT inverts it
        std::string Condition(const ShaderInstruction::Source& s)
        {
            return (s.modifier == 13 ? "!" : "") + Register(s.type, s.num);
        }

        // ifc and breakc compare two scalars, the operator is in the instruction token
        std::string Comparison(const ShaderInstruction& ins)
        {
            static const char* const operators[] = { "", ">", "==", ">=", "<", "!=", "<=" };
            UINT comparison = ins.control & 7;
            if (comparison == 0 || comparison == 7)
            {
                m_error = "comparison not supported";
                return "false";
            }

            return "(" + Source(ins.src[0]) + ").x " + operators[comparison] + " (" + Source(ins.src[1]) + ").x";
        }

        // 1 divides by w, 2 has a level bias in w, 3 the level in w and 4 the derivatives
        std::string Sample(UINT sampler, const std::string& coordinates, UINT kind, const std::string& ddx = "", const std::string& ddy = "")
        {
            m_usedSamplers |= 1u << sampler;
            UINT type = m_samplerTypes[sampler];
            char text[1024];
            const char* comps = (type == 3 || type == 4) ? "xyz" : "xy";
            if (kind == 3)
            {
                snprintf(text, sizeof(text), "tex%u.SampleLevel(smp%u, (%s).%s, (%s).w)", sampler, sampler, coordinates.c_str(), comps, coordinates.c_str());
            }
            else if (kind == 4)
            {
                snprintf(text, sizeof(text), "tex%u.SampleGrad(smp%u, (%s).%s, (%s).%s, (%s).%s)", sampler, sampler, coordinates.c_str(), comps, ddx.c_str(), comps, ddy.c_str(), comps);
            }
            else if (type == 1)
            {
                snprintf(text, sizeof(text), "tex%u.Sample(smp%u, float2((%s).x, 0.5))", sampler, sampler, coordinates.c_str());
            }
            else if (kind == 1)
            {
                snprintf(text, sizeof(text), "tex%u.Sample(smp%u, (%s).%s / (%s).w)", sampler, sampler, coordinates.c_str(), comps, coordinates.c_str());
            }
            else if (kind == 2)
            {
                snprintf(text, sizeof(text), "tex%u.SampleBias(smp%u, (%s).%s, clamp((%s).w, -16.0, 15.99))", sampler, sampler, coordinates.c_str(), comps, coordinates.c_str());
            }
            else
            {
                snprintf(text, sizeof(text), "tex%u.Sample(smp%u, (%s).%s)", sampler, sampler, coordinates.c_str(), comps);
            }

            return text;
        }

        std::string Translate(UINT options)
        {
            m_projectedStages = m_shader.isVertexShader ? 0 : options >> PixelProjectedShift;
            std::string body;
            if (!Emit(body)) return std::string();

            // D3D12 refuses a pixel shader input that the vertex shader doesn't declare
            bool usesLastCoordinates = m_shader.major == 3 && m_shader.isVertexShader;
            for (const DecodedShader::Input& input : m_shader.inputs)
            {
                usesLastCoordinates |= !m_shader.isVertexShader && input.usage == D3DDECLUSAGE_TEXCOORD && input.index >= 8;
            }

            std::string hlsl = m_shader.major == 3 ? "#define D3D9_SHADER_MODEL_3\n" : "";
            hlsl += usesLastCoordinates ? "#define D3D9_COORDINATES_8_9\n" : "";
            hlsl += s_commonHlsl;
            char line[512];

            // The registers after the float constants are filled by UploadExtraConstants in the same order
            int maxConstant = m_shader.maxConstant;
            if (maxConstant >= 0 || m_shader.usesIntegerConstants || m_shader.usesBumpStates)
            {
                snprintf(line, sizeof(line), "cbuffer D3D9Constants : register(b%d)\n{\n", m_shader.isVertexShader ? 0 : 1);
                hlsl += line;
                if (maxConstant >= 0)
                {
                    snprintf(line, sizeof(line), "    float4 c[%d];\n", maxConstant + 1);
                    hlsl += line;
                }

                if (m_shader.usesIntegerConstants)
                {
                    hlsl += "    int4 i[16];\n    int4 b[4];\n";
                }
                else if (m_shader.usesBumpStates)
                {
                    hlsl += "    float4 bumpMatrix[8];\n    float4 bumpLuminance[8];\n";
                }

                hlsl += "};\n";
            }

            for (UINT s = 0; s < MaxSamplers; s++)
            {
                if (!(m_usedSamplers & (1u << s))) continue;

                UINT type = m_samplerTypes[s];
                const char* texture = type == 3 ? "TextureCube" : type == 4 ? "Texture3D" : "Texture2D";
                snprintf(line, sizeof(line), "%s tex%u : register(t%u);\nSamplerState smp%u : register(s%u);\n", texture, s, s, s, s);
                hlsl += line;
            }

            if (m_shader.isVertexShader)
            {
                hlsl += "struct VS_INPUT\n{\n";
                for (const DecodedShader::Input& input : m_shader.inputs)
                {
                    const char* type = (options & (1u << input.reg)) ? "uint4" : (options & (0x10000u << input.reg)) ? "int4" : "float4";
                    snprintf(line, sizeof(line), "    %s v%u : %s%u;\n", type, input.reg, UsageSemantic(input.usage), input.index);
                    hlsl += line;
                }

                if (m_shader.inputs.empty())
                {
                    hlsl += "    uint id : SV_VertexID;\n";
                }

                hlsl += "};\n\nINTERSTAGE main(VS_INPUT IN)\n{\n    INTERSTAGE OUT = (INTERSTAGE)0;\n";
                for (const DecodedShader::Input& input : m_shader.inputs)
                {
                    snprintf(line, sizeof(line), "    float4 v%u = (float4)IN.v%u;\n", input.reg, input.reg);
                    hlsl += line;
                }

                // FEAR draws its lights with an equal depth test, drivers must not reorder the position math
                if (m_shader.major == 3)
                {
                    std::set<UINT> declared;
                    for (const DecodedShader::Input& output : m_shader.outputs)
                    {
                        if (!declared.insert(output.reg).second) continue;

                        snprintf(line, sizeof(line), "    %sfloat4 o%u = 0;\n", output.usage == D3DDECLUSAGE_POSITION ? "precise " : "", output.reg);
                        hlsl += line;
                    }
                }
                else
                {
                    hlsl += "    precise float4 oPos = 0;\n";
                    hlsl += "    float4 oD0 = 0, oD1 = 0, oT0 = 0, oT1 = 0, oT2 = 0, oT3 = 0, oT4 = 0, oT5 = 0, oT6 = 0, oT7 = 0;\n";
                    hlsl += "    float oFog = 0, oPts = 0;\n";
                }
            }
            else
            {
                hlsl += "struct PS_OUTPUT\n{\n";
                UINT outputs = m_shader.major == 1 ? 1u : m_colorOutputs;
                if (!outputs)
                {
                    outputs = 1;
                }

                for (UINT i = 0; i < 4; i++)
                {
                    if (outputs & (1u << i))
                    {
                        snprintf(line, sizeof(line), "    float4 c%u : SV_Target%u;\n", i, i);
                        hlsl += line;
                    }
                }

                if (m_writesDepth)
                {
                    hlsl += "    float depth : SV_Depth;\n";
                }

                hlsl += "};\n\nPS_OUTPUT main(INTERSTAGE IN)\n{\n    PS_OUTPUT OUT = (PS_OUTPUT)0;\n";
                if (m_shader.major == 3)
                {
                    hlsl += "    float4 v0 = 0, v1 = 0, v2 = 0, v3 = 0, v4 = 0, v5 = 0, v6 = 0, v7 = 0, v8 = 0, v9 = 0;\n";
                    for (const DecodedShader::Input& input : m_shader.inputs)
                    {
                        std::string member = InterstageMember(input);
                        if (member.empty() || member == "pos" || input.reg > 9)
                        {
                            m_error = std::string("input ") + UsageSemantic(input.usage) + std::to_string(input.index) + " not supported";
                            return std::string();
                        }

                        std::string mask = MaskText(input.mask);
                        snprintf(line, sizeof(line), "    v%u.%s = IN.%s.%s;\n", input.reg, mask.c_str(), member.c_str(), mask.c_str());
                        hlsl += line;
                    }

                    if (m_usesInputArray)
                    {
                        hlsl += "    float4 inputs[10] = { v0, v1, v2, v3, v4, v5, v6, v7, v8, v9 };\n";
                    }
                }
                else
                {
                    hlsl += "    float4 v0 = IN.d0, v1 = IN.d1;\n";
                    hlsl += "    float4 t0 = IN.t0, t1 = IN.t1, t2 = IN.t2, t3 = IN.t3, t4 = IN.t4, t5 = IN.t5, t6 = IN.t6, t7 = IN.t7;\n";
                }

                hlsl += "    float4 oC0 = 0, oC1 = 0, oC2 = 0, oC3 = 0;\n";
                hlsl += "    float oDepth = IN.pos.z;\n";
            }

            for (UINT constant : m_defined)
            {
                for (const ShaderInstruction& ins : m_shader.instructions)
                {
                    if (ins.opcode != 81 || ins.dstNum != constant) continue;

                    float values[4];
                    memcpy(values, ins.defValues, sizeof(values));
                    for (float& value : values)
                    {
                        if (!std::isfinite(value))
                        {
                            value = 0.0f;
                        }

                        if (!m_shader.isVertexShader && m_shader.major == 1)
                        {
                            value = std::clamp(value, -1.0f, 1.0f);
                        }
                    }

                    snprintf(line, sizeof(line), "    const float4 k%u = float4(%.9g, %.9g, %.9g, %.9g);\n", constant, values[0], values[1], values[2], values[3]);
                    hlsl += line;
                    break;
                }
            }

            // defi and defb become literals too, the first definition of a register counts
            std::set<UINT> integers = m_definedIntegers, booleans = m_definedBooleans;
            for (const ShaderInstruction& ins : m_shader.instructions)
            {
                int values[4];
                memcpy(values, ins.defValues, sizeof(values));
                if (ins.opcode == 48 && integers.erase(ins.dstNum))
                {
                    snprintf(line, sizeof(line), "    const int4 ki%u = int4(%d, %d, %d, %d);\n", ins.dstNum, values[0], values[1], values[2], values[3]);
                    hlsl += line;
                }
                else if (ins.opcode == 47 && booleans.erase(ins.dstNum))
                {
                    snprintf(line, sizeof(line), "    const bool kb%u = %s;\n", ins.dstNum, values[0] ? "true" : "false");
                    hlsl += line;
                }
            }

            if (!m_shader.isVertexShader && m_shader.major == 1)
            {
                m_temps.insert(0);
            }

            for (UINT temp : m_temps)
            {
                snprintf(line, sizeof(line), "    float4 r%u = 0;\n", temp);
                hlsl += line;
            }

            if (m_usesA0)
            {
                hlsl += "    int4 a0 = 0;\n";
            }

            hlsl += body;

            if (m_shader.isVertexShader)
            {
                if (m_shader.major == 3)
                {
                    for (const DecodedShader::Input& output : m_shader.outputs)
                    {
                        std::string member = InterstageMember(output), mask = MaskText(output.mask);
                        if (member.empty()) continue;

                        snprintf(line, sizeof(line), "    OUT.%s.%s = o%u.%s;\n", member.c_str(), mask.c_str(), output.reg, mask.c_str());
                        hlsl += line;
                    }
                }
                else
                {
                    hlsl += "    OUT.pos = oPos;\n    OUT.d0 = oD0;\n    OUT.d1 = oD1;\n";
                    hlsl += "    OUT.t0 = oT0;\n    OUT.t1 = oT1;\n    OUT.t2 = oT2;\n    OUT.t3 = oT3;\n    OUT.t4 = oT4;\n    OUT.t5 = oT5;\n    OUT.t6 = oT6;\n    OUT.t7 = oT7;\n";
                }

                hlsl += "    d3d9_finish_vertex(OUT);\n    return OUT;\n}\n";
            }
            else
            {
                // In ps_1_x the final value of r0 is the pixel color
                if (m_shader.major == 1)
                {
                    hlsl += "    oC0 = r0;\n";
                }

                hlsl += "    OUT.c0 = d3d9_finish_pixel(oC0, IN);\n";
                UINT outputs = m_shader.major == 1 ? 1u : m_colorOutputs;
                for (UINT i = 1; i < 4; i++)
                {
                    if (outputs & (1u << i))
                    {
                        snprintf(line, sizeof(line), "    OUT.c%u = oC%u;\n", i, i);
                        hlsl += line;
                    }
                }

                if (m_writesDepth)
                {
                    hlsl += "    OUT.depth = oDepth;\n";
                }

                hlsl += "    return OUT;\n}\n";
            }

            return hlsl;
        }

        std::string m_error;

    private:
        const DecodedShader& m_shader;
        UINT m_samplerTypes[MaxSamplers];
        std::set<UINT> m_defined;
        std::set<UINT> m_definedIntegers;
        std::set<UINT> m_definedBooleans;
        std::set<UINT> m_temps;
        bool m_usesA0 = false;
        bool m_usesInputArray = false;
        bool m_writesDepth = false;
        UINT m_colorOutputs = 0;
        UINT m_usedSamplers = 0;
        UINT m_projectedStages = 0;

        // Steps of the open loop blocks, empty for rep, and the aL counters of the open loops
        std::vector<std::string> m_loopSteps;
        std::vector<UINT> m_counters;
        UINT m_loopCount = 0;
        UINT m_callDepth = 0;
    };

    std::string TranslateShader(const DecodedShader& shader, UINT options, const UINT* samplerTypes)
    {
        Emitter emitter(shader, samplerTypes);
        std::string source = emitter.Translate(options);
        if (source.empty())
        {
            Log("Shader %016llX (%s_%u_%u) not translated: %s", (unsigned long long)shader.hash, shader.isVertexShader ? "vs" : "ps", shader.major, shader.minor, emitter.m_error.c_str());
        }

        return source;
    }

    std::string PixelFeatureDefines(UINT features)
    {
        std::string defines;
        if (features & PixelAlphaTest)
        {
            defines += "#define D3D9_ALPHA_TEST\n";
        }

        if (features & PixelClipPlanes)
        {
            defines += "#define D3D9_CLIP_PLANES\n";
        }

        return defines;
    }

    // ========================
    // Built-in Shaders
    // ========================

    // Handles only what FEAR and D3DX need, colors and texture coordinates are passed through
    const char* GetFixedFunctionVSSource(bool isPretransformed)
    {
        static std::string sources[2];
        std::string& source = sources[isPretransformed ? 1 : 0];
        if (!source.empty()) return source.c_str();

        source = s_commonHlsl;
        source += isPretransformed ? "#define PRETRANSFORMED\n" : "";
        source +=
            "struct VS_INPUT\n"
            "{\n"
            "#ifdef PRETRANSFORMED\n"
            "    float4 pos : POSITIONT0;\n"
            "#else\n"
            "    float4 pos : POSITION0;\n"
            "#endif\n"
            "    float4 d0 : COLOR0;\n"
            "    float4 d1 : COLOR1;\n"
            "    float4 t0 : TEXCOORD0;\n"
            "    float4 t1 : TEXCOORD1;\n"
            "    float4 t2 : TEXCOORD2;\n"
            "    float4 t3 : TEXCOORD3;\n"
            "};\n"
            "INTERSTAGE main(VS_INPUT IN)\n"
            "{\n"
            "    INTERSTAGE OUT = (INTERSTAGE)0;\n"
            "#ifdef PRETRANSFORMED\n"
            "    float w = IN.pos.w != 0 ? 1.0 / IN.pos.w : 1.0;\n"
            "    float2 ndc = float2((IN.pos.x - ff_viewport.x) * ff_viewport.z * 2.0 - 1.0, 1.0 - (IN.pos.y - ff_viewport.y) * ff_viewport.w * 2.0);\n"
            "    OUT.pos = float4(ndc * w, IN.pos.z * w, w);\n"
            "#else\n"
            "    float4 p = float4(IN.pos.xyz, 1.0);\n"
            "    OUT.pos = float4(dot(p, ff_worldViewProj[0]), dot(p, ff_worldViewProj[1]), dot(p, ff_worldViewProj[2]), dot(p, ff_worldViewProj[3]));\n"
            "#endif\n"
            // D3D9 gives white for a declaration without a diffuse color, the null stream would give zeros
            "    OUT.d0 = ff_stageArgs[0].w != 0 ? IN.d0 : 1.0;\n"
            "    OUT.d1 = ff_stageArgs[1].w != 0 ? IN.d1 : 0.0;\n"
            "    OUT.t0 = IN.t0;\n"
            "    OUT.t1 = IN.t1;\n"
            "    OUT.t2 = IN.t2;\n"
            "    OUT.t3 = IN.t3;\n"
            "    d3d9_finish_vertex(OUT);\n"
            "    return OUT;\n"
            "}\n";
        return source.c_str();
    }

    // Fixed-function texture stages 0 and 1, driven by constants so one shader covers every combination
    const char* GetFixedFunctionPSSource()
    {
        static std::string source;
        if (!source.empty()) return source.c_str();

        source = s_commonHlsl;
        source +=
            "Texture2D tex0 : register(t0);\n"
            "Texture2D tex1 : register(t1);\n"
            "SamplerState smp0 : register(s0);\n"
            "SamplerState smp1 : register(s1);\n"
            "float4 ff_arg(int a, float4 current, float4 diffuse, float4 tex, float4 specular)\n"
            "{\n"
            "    int sel = a & 7;\n"
            "    float4 v = sel == 0 ? diffuse : sel == 1 ? current : sel == 2 ? tex : sel == 3 ? ff_textureFactor : sel == 4 ? specular : current;\n"
            "    if (a & 0x10) v = 1.0 - v;\n"
            "    if (a & 0x20) v = v.aaaa;\n"
            "    return v;\n"
            "}\n"
            "float4 ff_op(int op, float4 a1, float4 a2, float4 current, float4 diffuse, float4 tex)\n"
            "{\n"
            "    if (op == 2) return a1;\n"
            "    if (op == 3) return a2;\n"
            "    if (op == 4) return a1 * a2;\n"
            "    if (op == 5) return saturate(a1 * a2 * 2.0);\n"
            "    if (op == 6) return saturate(a1 * a2 * 4.0);\n"
            "    if (op == 7) return saturate(a1 + a2);\n"
            "    if (op == 8) return saturate(a1 + a2 - 0.5);\n"
            "    if (op == 9) return saturate((a1 + a2 - 0.5) * 2.0);\n"
            "    if (op == 10) return saturate(a1 - a2);\n"
            "    if (op == 11) return saturate(a1 + a2 - a1 * a2);\n"
            "    if (op == 12) return lerp(a2, a1, diffuse.a);\n"
            "    if (op == 13) return lerp(a2, a1, tex.a);\n"
            "    if (op == 14) return lerp(a2, a1, ff_textureFactor.a);\n"
            "    if (op == 16) return lerp(a2, a1, current.a);\n"
            "    return current;\n"
            "}\n"
            "float4 main(INTERSTAGE IN) : SV_Target0\n"
            "{\n"
            "    float4 current = IN.d0;\n"
            "    for (int s = 0; s < 2; s++)\n"
            "    {\n"
            "        int colorOp = (int)ff_stage[s].x;\n"
            "        if (colorOp <= 1) break;\n"
            "        float4 tex = 1.0;\n"
            "        if (ff_stageArgs[s].z != 0) tex = s == 0 ? tex0.Sample(smp0, IN.t0.xy) : tex1.Sample(smp1, IN.t1.xy);\n"
            "        float4 c = ff_op(colorOp, ff_arg((int)ff_stage[s].y, current, IN.d0, tex, IN.d1), ff_arg((int)ff_stage[s].z, current, IN.d0, tex, IN.d1), current, IN.d0, tex);\n"
            "        int alphaOp = (int)ff_stage[s].w;\n"
            "        float a = alphaOp <= 1 ? current.a : ff_op(alphaOp, ff_arg((int)ff_stageArgs[s].x, current, IN.d0, tex, IN.d1), ff_arg((int)ff_stageArgs[s].y, current, IN.d0, tex, IN.d1), current, IN.d0, tex).a;\n"
            "        current = float4(c.rgb, a);\n"
            "    }\n"
            "    return d3d9_finish_pixel(current, IN);\n"
            "}\n";
        return source.c_str();
    }

    // One triangle covers the destination viewport
    const char* GetBlitSource()
    {
        static std::string source;
        if (!source.empty()) return source.c_str();

        source = s_commonHlsl;
        source +=
            "struct BLIT\n"
            "{\n"
            "    float4 pos : SV_Position;\n"
            "    float2 uv : TEXCOORD0;\n"
            "};\n"
            "#ifdef BLIT_VS\n"
            "BLIT main(uint id : SV_VertexID)\n"
            "{\n"
            "    BLIT o;\n"
            "    float2 p = float2((id << 1) & 2, id & 2);\n"
            "    o.pos = float4(p * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);\n"
            "    o.uv = ff_blit.xy + p * ff_blit.zw;\n"
            "    return o;\n"
            "}\n"
            // SSAAScale resolve filtered as in Direct3D 9, each source pixel weighs the area it covers
            // ff_blit.xy is source pixels per destination pixel, ff_blit.z averages 8-bit in linear light
            "#elif defined(BLIT_RESOLVE)\n"
            "Texture2D tex0 : register(t0);\n"
            "float3 d3d9_to_linear(float3 c) { return c <= 0.04045 ? c / 12.92 : pow((c + 0.055) / 1.055, 2.4); }\n"
            "float3 d3d9_to_srgb(float3 c) { return c <= 0.0031308 ? c * 12.92 : 1.055 * pow(c, 1.0 / 2.4) - 0.055; }\n"
            "float4 main(BLIT i) : SV_Target0\n"
            "{\n"
            "    uint width, height;\n"
            "    tex0.GetDimensions(width, height);\n"
            "    float2 first = floor(i.pos.xy) * ff_blit.xy;\n"
            "    float2 last = first + ff_blit.xy;\n"
            "    int2 start = (int2)floor(first);\n"
            "    int2 end = min((int2)ceil(last), int2(width, height));\n"
            "    float3 sum = 0;\n"
            "    float total = 0;\n"
            "    for (int y = start.y; y < end.y; y++)\n"
            "    {\n"
            "        float wy = saturate(min(last.y, y + 1.0) - max(first.y, (float)y));\n"
            "        for (int x = start.x; x < end.x; x++)\n"
            "        {\n"
            "            float w = wy * saturate(min(last.x, x + 1.0) - max(first.x, (float)x));\n"
            "            float3 c = tex0.Load(int3(x, y, 0)).rgb;\n"
            "            sum += (ff_blit.z != 0 ? d3d9_to_linear(c) : c) * w;\n"
            "            total += w;\n"
            "        }\n"
            "    }\n"
            "    float3 color = sum / max(total, 1e-6);\n"
            "    return float4(ff_blit.z != 0 ? d3d9_to_srgb(color) : color, 1.0);\n"
            "}\n"
            // The scale ratio comes from the derivatives of uv
            // Shrinking averages like the resolve, growing uses a Catmull-Rom curve from 9 bilinear samples
            "#elif defined(BLIT_SCALE)\n"
            "Texture2D tex0 : register(t0);\n"
            "Texture2D tex1 : register(t1);\n"
            "SamplerState smp0 : register(s0);\n"
            "float3 d3d9_to_linear(float3 c) { return c <= 0.04045 ? c / 12.92 : pow((c + 0.055) / 1.055, 2.4); }\n"
            "float3 d3d9_to_srgb(float3 c) { return c <= 0.0031308 ? c * 12.92 : 1.055 * pow(c, 1.0 / 2.4) - 0.055; }\n"
            "float3 d3d9_scale(float2 uv)\n"
            "{\n"
            "    uint width, height;\n"
            "    tex0.GetDimensions(width, height);\n"
            "    float2 size = float2(width, height);\n"
            "    float2 ratio = float2(ddx(uv.x), ddy(uv.y)) * size;\n"
            "    float2 center = uv * size;\n"
            "    if (all(abs(ratio - 1.0) < 0.001))\n"
            "        return tex0.Load(int3(center, 0)).rgb;\n"
            "    if (ratio.x > 1.0 || ratio.y > 1.0)\n"
            "    {\n"
            "        float2 first = center - ratio * 0.5;\n"
            "        float2 last = center + ratio * 0.5;\n"
            "        int2 start = max((int2)floor(first), int2(0, 0));\n"
            "        int2 end = min((int2)ceil(last), int2(width, height));\n"
            "        float3 sum = 0;\n"
            "        float total = 0;\n"
            "        for (int y = start.y; y < end.y; y++)\n"
            "        {\n"
            "            float wy = saturate(min(last.y, y + 1.0) - max(first.y, (float)y));\n"
            "            for (int x = start.x; x < end.x; x++)\n"
            "            {\n"
            "                float w = wy * saturate(min(last.x, x + 1.0) - max(first.x, (float)x));\n"
            "                sum += d3d9_to_linear(tex0.Load(int3(x, y, 0)).rgb) * w;\n"
            "                total += w;\n"
            "            }\n"
            "        }\n"
            "        return d3d9_to_srgb(sum / max(total, 1e-6));\n"
            "    }\n"
            "    float2 base = floor(center - 0.5) + 0.5;\n"
            "    float2 f = center - base;\n"
            "    float2 w0 = f * (-0.5 + f * (1.0 - 0.5 * f));\n"
            "    float2 w1 = 1.0 + f * f * (-2.5 + 1.5 * f);\n"
            "    float2 w2 = f * (0.5 + f * (2.0 - 1.5 * f));\n"
            "    float2 w3 = f * f * (-0.5 + 0.5 * f);\n"
            "    float2 w12 = w1 + w2;\n"
            "    float2 p0 = (base - 1.0) / size;\n"
            "    float2 p1 = (base + w2 / w12) / size;\n"
            "    float2 p2 = (base + 2.0) / size;\n"
            "    float3 c = (tex0.SampleLevel(smp0, float2(p0.x, p0.y), 0).rgb * w0.x + tex0.SampleLevel(smp0, float2(p1.x, p0.y), 0).rgb * w12.x + tex0.SampleLevel(smp0, float2(p2.x, p0.y), 0).rgb * w3.x) * w0.y;\n"
            "    c += (tex0.SampleLevel(smp0, float2(p0.x, p1.y), 0).rgb * w0.x + tex0.SampleLevel(smp0, float2(p1.x, p1.y), 0).rgb * w12.x + tex0.SampleLevel(smp0, float2(p2.x, p1.y), 0).rgb * w3.x) * w12.y;\n"
            "    c += (tex0.SampleLevel(smp0, float2(p0.x, p2.y), 0).rgb * w0.x + tex0.SampleLevel(smp0, float2(p1.x, p2.y), 0).rgb * w12.x + tex0.SampleLevel(smp0, float2(p2.x, p2.y), 0).rgb * w3.x) * w3.y;\n"
            "    return saturate(c);\n"
            "}\n"
            "float4 main(BLIT i) : SV_Target0\n"
            "{\n"
            "    float3 c = d3d9_scale(i.uv);\n"
            // Applies the gamma ramp of the game from a 256x1 texture
            "#ifdef BLIT_GAMMA\n"
            "    float3 index = saturate(c) * (255.0 / 256.0) + 0.5 / 256.0;\n"
            "    c = float3(tex1.SampleLevel(smp0, float2(index.r, 0.5), 0).r, tex1.SampleLevel(smp0, float2(index.g, 0.5), 0).g, tex1.SampleLevel(smp0, float2(index.b, 0.5), 0).b);\n"
            "#endif\n"
            "    return float4(c, 1.0);\n"
            "}\n"
            "#else\n"
            "Texture2D tex0 : register(t0);\n"
            "SamplerState smp0 : register(s0);\n"
            "float4 main(BLIT i) : SV_Target0\n"
            "{\n"
            "    return tex0.Sample(smp0, i.uv);\n"
            "}\n"
            "#endif\n";
        return source.c_str();
    }
}

// DXBC (SM4/4.1) -> GLSL ES 3.00 translator, run at load time over the user's own effect files.
// Registers are ivec4 so integer/boolean bit patterns survive untouched.
using System;
using System.Collections.Generic;
using System.Globalization;
using System.Text;

namespace Microsoft.Xna.Framework.Graphics
{
    internal class DxbcResult
    {
        public string Glsl;
        public List<VertexAttribute> Attributes = new List<VertexAttribute>();
        public int TextureMask;
        public int[] SamplerForTexture = new int[16];
    }

    internal class Dxbc
    {
        class Sig { public string Name; public int Index, Reg, Mask, SysValue; }
        class Op
        {
            public int Type, Comps, Sel, Mask, Reg, Idx1; public int[] Swz = { 0, 1, 2, 3 };
            public bool Neg, Abs; public uint[] Imm; public string Rel = "";
        }

        readonly byte[] b; readonly bool vs; readonly int[] cbNames;
        List<Sig> isig = new List<Sig>(), osig = new List<Sig>();
        uint[] t; int p;
        readonly StringBuilder body = new StringBuilder(), decl = new StringBuilder();
        int indent = 1;
        readonly DxbcResult res = new DxbcResult();
        const string C = "xyzw";

        // cbNames[slot] = index of the constant buffer inside the effect
        public static DxbcResult Translate(byte[] code, bool vertex, int[] cbNames)
        {
            return new Dxbc(code, vertex, cbNames).Run();
        }

        Dxbc(byte[] code, bool vertex, int[] cb) { b = code; vs = vertex; cbNames = cb; }

        int I(int o) { return BitConverter.ToInt32(b, o); }
        string Str(int o) { int e = o; while (b[e] != 0) e++; return Encoding.ASCII.GetString(b, o, e - o); }

        List<Sig> ReadSig(int o)
        {
            var r = new List<Sig>(); int n = I(o);
            for (int i = 0; i < n; i++)
            {
                int e = o + 8 + i * 24;
                r.Add(new Sig { Name = Str(o + I(e)).ToUpperInvariant(), Index = I(e + 4), SysValue = I(e + 8), Reg = I(e + 16), Mask = b[e + 20] });
            }
            return r;
        }

        static string Varying(Sig s)
        {
            if (s.Name == "COLOR") return s.Index == 0 ? "vFrontColor" : "vFrontSecondaryColor";
            return "v" + (s.Name == "TEXCOORD" ? "TexCoord" : s.Name) + s.Index;
        }

        DxbcResult Run()
        {
            if (Encoding.ASCII.GetString(b, 0, 4) != "DXBC") throw new Exception("not DXBC");
            int chunks = I(28);
            for (int i = 0; i < chunks; i++)
            {
                int o = I(32 + i * 4); var tag = Encoding.ASCII.GetString(b, o, 4); int len = I(o + 4);
                if (tag == "ISGN") isig = ReadSig(o + 8);
                else if (tag == "OSGN") osig = ReadSig(o + 8);
                else if (tag == "SHDR" || tag == "SHEX")
                {
                    t = new uint[len / 4]; Buffer.BlockCopy(b, o + 8, t, 0, len / 4 * 4);
                }
            }
            if (t == null) throw new Exception("no shader chunk");
            var outer = new StringBuilder("#version 300 es\nprecision highp float;\nprecision highp int;\nprecision highp sampler2D;\n");
            if (vs)
            {
                outer.Append("uniform vec4 posFixup;\n");
                foreach (var s in isig)
                {
                    outer.AppendFormat("in vec4 vin{0};\n", s.Reg);
                    VertexElementUsage u;
                    switch (s.Name)
                    {
                        case "COLOR": u = VertexElementUsage.Color; break;
                        case "TEXCOORD": u = VertexElementUsage.TextureCoordinate; break;
                        case "NORMAL": u = VertexElementUsage.Normal; break;
                        default: u = VertexElementUsage.Position; break;
                    }
                    res.Attributes.Add(new VertexAttribute { name = "vin" + s.Reg, usage = u, index = s.Index });
                }
                foreach (var s in osig) if (s.SysValue != 1) outer.AppendFormat("out vec4 {0};\n", Varying(s));
            }
            else
            {
                outer.Append("out vec4 oC0;\n");
                foreach (var s in isig) if (s.SysValue != 1) outer.AppendFormat("in vec4 {0};\n", Varying(s));
            }
            p = 2; int end = (int)t[1];
            while (p < end)
            {
                uint tok = t[p]; int op = (int)(tok & 0x7FF);
                int len = op == 53 ? (int)t[p + 1] : (int)((tok >> 24) & 0x7F);
                int next = p + Math.Max(len, 1);
                int q = p + 1; uint x = tok; while ((x & 0x80000000) != 0 && op != 53) x = t[q++];
                p = q; Instr(op, tok); p = next;
            }
            outer.Append(decl).Append("void main()\n{\n");
            if (vs) foreach (var s in osig) if (s.SysValue != 1) outer.AppendFormat("\t{0} = vec4(0.0);\n", Varying(s));
            outer.Append(body);
            if (vs) outer.Append("\tgl_Position.y = gl_Position.y * posFixup.y;\n\tgl_Position.xy += posFixup.x * posFixup.zw * gl_Position.ww;\n\tgl_Position.z = gl_Position.z * 2.0 - gl_Position.w;\n");
            outer.Append("}\n");
            res.Glsl = outer.ToString();
            return res;
        }

        Op Operand()
        {
            uint k = t[p++]; var o = new Op();
            int nc = (int)(k & 3); o.Comps = nc == 2 ? 4 : nc; o.Sel = (int)((k >> 2) & 3);
            if (nc == 2)
            {
                if (o.Sel == 0) o.Mask = (int)((k >> 4) & 15);
                else if (o.Sel == 1) for (int i = 0; i < 4; i++) o.Swz[i] = (int)((k >> (4 + 2 * i)) & 3);
                else for (int i = 0; i < 4; i++) o.Swz[i] = (int)((k >> 4) & 3);
            }
            else { o.Mask = 1; o.Swz = new int[4]; }
            o.Type = (int)((k >> 12) & 0xFF); int dim = (int)((k >> 20) & 3);
            uint x = k;
            while ((x & 0x80000000) != 0)
            {
                x = t[p++];
                if ((x & 0x3F) == 1) { int m = (int)((x >> 6) & 0xFF); o.Neg = (m & 1) != 0; o.Abs = (m & 2) != 0; }
            }
            if (o.Type == 4)
            {
                int n = nc == 2 ? 4 : 1; o.Imm = new uint[4];
                for (int i = 0; i < n; i++) o.Imm[i] = t[p++];
                if (nc == 2) for (int i = 0; i < 4; i++) o.Swz[i] = i;
                return o;
            }
            for (int d = 0; d < dim; d++)
            {
                int rep = (int)((k >> (22 + 3 * d)) & 7);
                if (rep != 0 && rep != 2 && rep != 3) throw new NotSupportedException("DXBC index representation " + rep);
                int v = rep == 2 ? 0 : (int)t[p++]; if (d == 0) o.Reg = v; else o.Idx1 = v;
                if (rep != 0)
                {
                    if (d == 0) throw new NotSupportedException("DXBC relative register");
                    o.Rel = Read(Operand(), 1, false) + " + ";
                }
            }
            return o;
        }

        static string Lit(uint u)
        {
            float f = BitConverter.ToSingle(BitConverter.GetBytes(u), 0);
            if (float.IsNaN(f) || float.IsInfinity(f) || (f == 0 && u != 0)) return "intBitsToFloat(" + LitI(u) + ")";
            var s = f.ToString("R", CultureInfo.InvariantCulture);
            return s.IndexOfAny(new[] { '.', 'E', 'e' }) < 0 ? s + ".0" : s;
        }
        static string LitI(uint u) { return u == 0x80000000 ? "(-2147483647-1)" : unchecked((int)u).ToString(CultureInfo.InvariantCulture); }

        static int Count(int mask) { int n = 0; for (int i = 0; i < 4; i++) if ((mask & (1 << i)) != 0) n++; return n; }
        static string MaskStr(int mask) { var s = ""; for (int i = 0; i < 4; i++) if ((mask & (1 << i)) != 0) s += C[i]; return s; }

        // Reads the components selected by the destination mask.
        string Read(Op o, int mask, bool asFloat)
        {
            int n = Count(mask); string sw = ""; var parts = new List<string>();
            for (int i = 0; i < 4; i++)
                if ((mask & (1 << i)) != 0)
                {
                    if (o.Type == 4)
                    {
                        uint u = o.Imm[o.Swz[i]]; parts.Add(asFloat ? Lit(u) : LitI(u));
                    }
                    else sw += C[o.Swz[i]];
                }
            string r;
            if (o.Type == 4)
                r = n == 1 ? parts[0] : (asFloat ? "vec" : "ivec") + n + "(" + string.Join(", ", parts.ToArray()) + ")";
            else if (o.Type == 0) r = asFloat ? "intBitsToFloat(r" + o.Reg + "." + sw + ")" : "r" + o.Reg + "." + sw;
            else if (o.Type == 8)
            {
                r = Cb(o.Reg) + "[" + o.Rel + o.Idx1 + "]." + sw; if (asFloat) r = "intBitsToFloat(" + r + ")";
            }
            else if (o.Type == 1)
            {
                string name = null;
                if (vs) name = "vin" + o.Reg;
                else foreach (var s in isig) if (s.Reg == o.Reg && (s.Mask & (1 << o.Swz[First(mask)])) != 0) name = s.SysValue == 1 ? "gl_FragCoord" : Varying(s);
                if (name == null) throw new NotSupportedException("DXBC input v" + o.Reg);
                r = name + "." + sw; if (!asFloat) r = "floatBitsToInt(" + r + ")";
            }
            else throw new NotSupportedException("DXBC operand type " + o.Type);
            if (o.Abs) r = "abs(" + r + ")";
            if (o.Neg) r = "(-" + r + ")";
            return r;
        }
        static int First(int mask) { for (int i = 0; i < 4; i++) if ((mask & (1 << i)) != 0) return i; return 0; }

        string Cb(int slot) { return (vs ? "v_kcb" : "p_kcb") + cbNames[slot]; }

        void Line(string s) { body.Append('\t', indent).Append(s).Append('\n'); }

        void Write(Op d, string e, bool isFloat, bool sat)
        {
            if (d.Type == 13) return;
            int n = Count(d.Mask); string m = MaskStr(d.Mask);
            if (sat) { e = "clamp(" + e + ", 0.0, 1.0)"; }
            if (d.Type == 0) Line("r" + d.Reg + "." + m + " = " + (isFloat ? "floatBitsToInt(" + e + ")" : e) + ";");
            else if (d.Type == 2)
            {
                string name = "oC" + d.Reg;
                if (vs) foreach (var s in osig) if (s.Reg == d.Reg) name = s.SysValue == 1 ? "gl_Position" : Varying(s);
                Line(name + "." + m + " = " + (isFloat ? e : "intBitsToFloat(" + e + ")") + ";");
            }
            else throw new NotSupportedException("DXBC dest type " + d.Type);
        }

        // Component-wise comparison giving 0 / -1
        static string Cmp(int n, string fn, string op, string a, string c)
        {
            return n == 1 ? "((" + a + " " + op + " " + c + ") ? -1 : 0)" : "(-ivec" + n + "(" + fn + "(" + a + ", " + c + ")))";
        }

        void Instr(int op, uint tok)
        {
            bool sat = (tok & (1 << 13)) != 0, nz = (tok & (1 << 18)) != 0;
            Op d, a, c, e; int m, n;
            switch (op)
            {
                case 88: a = Operand(); decl.AppendFormat("uniform sampler2D t{0};\n", a.Reg); break;
                case 89: a = Operand(); decl.AppendFormat("uniform ivec4 {0}[{1}];\n", Cb(a.Reg), a.Idx1); break;
                case 104: for (int i = 0; i < (int)t[p]; i++) decl.AppendFormat("ivec4 r{0} = ivec4(0);\n", i); break;
                case 90: case 95: case 96: case 97: case 98: case 99: case 100: case 101: case 102: case 103: case 106: case 58: case 53: break;

                case 0: case 14: case 56: case 51: case 52:
                    d = Operand(); a = Operand(); c = Operand(); m = d.Mask;
                    {
                        string x = Read(a, m, true), y = Read(c, m, true);
                        string r = op == 0 ? "(" + x + " + " + y + ")" : op == 14 ? "(" + x + " / " + y + ")" : op == 56 ? "(" + x + " * " + y + ")"
                            : (op == 51 ? "min(" : "max(") + x + ", " + y + ")";
                        Write(d, r, true, sat);
                    }
                    break;
                case 50:
                    d = Operand(); a = Operand(); c = Operand(); e = Operand(); m = d.Mask;
                    Write(d, "(" + Read(a, m, true) + " * " + Read(c, m, true) + " + " + Read(e, m, true) + ")", true, sat); break;
                case 15: case 16: case 17:
                    d = Operand(); a = Operand(); c = Operand();
                    {
                        int dm = op == 15 ? 3 : op == 16 ? 7 : 15; string r = "dot(" + Read(a, dm, true) + ", " + Read(c, dm, true) + ")";
                        n = Count(d.Mask); if (n > 1) r = "vec" + n + "(" + r + ")";
                        Write(d, r, true, sat);
                    }
                    break;
                case 54:
                    d = Operand(); a = Operand();
                    { bool f = sat || a.Neg || a.Abs || d.Type == 2; Write(d, Read(a, d.Mask, f), f, sat); }
                    break;
                case 55:
                    d = Operand(); a = Operand(); c = Operand(); e = Operand();
                    {
                        // component by component: no dependency on bvec mix() support
                        bool f = sat || c.Neg || c.Abs || e.Neg || e.Abs; n = Count(d.Mask); var parts = new List<string>();
                        for (int i = 0; i < 4; i++)
                            if ((d.Mask & (1 << i)) != 0)
                                parts.Add("(" + Read(a, 1 << i, false) + " != 0 ? " + Read(c, 1 << i, f) + " : " + Read(e, 1 << i, f) + ")");
                        Write(d, n == 1 ? parts[0] : (f ? "vec" : "ivec") + n + "(" + string.Join(", ", parts.ToArray()) + ")", f, sat);
                    }
                    break;
                case 24: case 29: case 49: case 57:
                    d = Operand(); a = Operand(); c = Operand(); m = d.Mask; n = Count(m);
                    Write(d, Cmp(n, op == 24 ? "equal" : op == 29 ? "greaterThanEqual" : op == 49 ? "lessThan" : "notEqual",
                        op == 24 ? "==" : op == 29 ? ">=" : op == 49 ? "<" : "!=", Read(a, m, true), Read(c, m, true)), false, false); break;
                case 32: case 33: case 34: case 39:
                    d = Operand(); a = Operand(); c = Operand(); m = d.Mask; n = Count(m);
                    Write(d, Cmp(n, op == 32 ? "equal" : op == 33 ? "greaterThanEqual" : op == 34 ? "lessThan" : "notEqual",
                        op == 32 ? "==" : op == 33 ? ">=" : op == 34 ? "<" : "!=", Read(a, m, false), Read(c, m, false)), false, false); break;
                case 1: case 60: case 87: case 30:
                    d = Operand(); a = Operand(); c = Operand(); m = d.Mask;
                    Write(d, "(" + Read(a, m, false) + (op == 1 ? " & " : op == 60 ? " | " : op == 87 ? " ^ " : " + ") + Read(c, m, false) + ")", false, false); break;
                case 59: d = Operand(); a = Operand(); Write(d, "(~" + Read(a, d.Mask, false) + ")", false, false); break;
                case 40: d = Operand(); a = Operand(); Write(d, "(-" + Read(a, d.Mask, false) + ")", false, false); break;
                case 43: d = Operand(); a = Operand(); n = Count(d.Mask); Write(d, (n == 1 ? "float" : "vec" + n) + "(" + Read(a, d.Mask, false) + ")", true, sat); break;
                case 27: d = Operand(); a = Operand(); n = Count(d.Mask); Write(d, (n == 1 ? "int" : "ivec" + n) + "(" + Read(a, d.Mask, true) + ")", false, false); break;
                case 11: case 12: case 25: case 26: case 47: case 64: case 65: case 66: case 67: case 68: case 75:
                    d = Operand(); a = Operand();
                    {
                        string f = op == 11 ? "dFdx" : op == 12 ? "dFdy" : op == 25 ? "exp2" : op == 26 ? "fract" : op == 47 ? "log2" : op == 64 ? "roundEven"
                            : op == 65 ? "floor" : op == 66 ? "ceil" : op == 67 ? "trunc" : op == 68 ? "inversesqrt" : "sqrt";
                        Write(d, f + "(" + Read(a, d.Mask, true) + ")", true, sat);
                    }
                    break;
                case 77:
                    d = Operand(); c = Operand(); a = Operand();
                    {
                        // both destinations may alias the source
                        int all = (d.Type == 13 ? 0 : d.Mask) | (c.Type == 13 ? 0 : c.Mask); n = Count(all);
                        string ty = n == 1 ? "float" : "vec" + n;
                        Line("{ " + ty + " sc = " + Read(a, all, true) + ";"); indent++;
                        Write(d, "sin(" + Pick(all, d.Mask, n) + ")", true, sat); Write(c, "cos(" + Pick(all, c.Mask, n) + ")", true, sat);
                        indent--; Line("}");
                    }
                    break;
                case 69: case 72: case 74:
                    d = Operand(); a = Operand(); c = Operand(); e = Operand();
                    {
                        if ((res.TextureMask & (1 << c.Reg)) != 0 && res.SamplerForTexture[c.Reg] != e.Reg)
                            throw new NotSupportedException("DXBC texture with two samplers");
                        res.TextureMask |= 1 << c.Reg; res.SamplerForTexture[c.Reg] = e.Reg;
                        string sw = ""; for (int i = 0; i < 4; i++) if ((d.Mask & (1 << i)) != 0) sw += C[c.Swz[i]];
                        string x = "";
                        if (op != 69) { var l = Operand(); x = ", " + Read(l, 1, true); }
                        Write(d, (op == 72 ? "textureLod(t" : "texture(t") + c.Reg + ", " + Read(a, 3, true) + x + ")." + sw, true, sat);
                    }
                    break;
                case 31: a = Operand(); Line("if (" + Read(a, 1, false) + (nz ? " != 0)" : " == 0)")); Line("{"); indent++; break;
                case 18: indent--; Line("}"); Line("else"); Line("{"); indent++; break;
                case 21: case 22: indent--; Line("}"); break;
                case 48: Line("for (;;)"); Line("{"); indent++; break;
                case 2: Line("break;"); break;
                case 3: a = Operand(); Line("if (" + Read(a, 1, false) + (nz ? " != 0" : " == 0") + ") break;"); break;
                case 13: a = Operand(); Line("if (" + Read(a, 1, false) + (nz ? " != 0" : " == 0") + ") discard;"); break;
                case 63: a = Operand(); Line("if (" + Read(a, 1, false) + (nz ? " != 0" : " == 0") + ") return;"); break;
                case 62: if (indent > 1) Line("return;"); break;
                default: throw new NotSupportedException("DXBC opcode " + op);
            }
        }

        static string Pick(int all, int mask, int n)
        {
            if (n == 1) return "sc";
            string s = "sc."; int k = 0;
            for (int i = 0; i < 4; i++) if ((all & (1 << i)) != 0) { if ((mask & (1 << i)) != 0) s += C[k]; k++; }
            return s;
        }

        // MonoGame's own MojoShader output (GLSL 1.x) -> ES 3.00, so both kinds link together.
        public static string Upgrade(string src, bool vertex)
        {
            if (src.StartsWith("#version")) return src;
            src = src.TrimEnd('\0').Replace("mediump", "highp").Replace("texture2D(", "texture(").Replace("attribute ", "in ")
                .Replace("varying ", vertex ? "out " : "in ").Replace("gl_FragColor", "oC0");
            return "#version 300 es\nprecision highp float;\nprecision highp int;\n" + (vertex ? "" : "out vec4 oC0;\n") + src;
        }
    }
}

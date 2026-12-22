// hlsl2glsl.cpp — host/shaders.cpp's HLSL as GLSL ES 1.00. See hlsl2glsl.h.
//
// The rewrites, in the order they run:
//   cbuffer            each member becomes a uniform; its place in the draw's blob is recorded. A struct array
//                      (the lights) flattens to one vec4 array, and lights[N].member to an index into it.
//   textures/samplers  Texture2D/3D/Cube become sampler2D/samplerCube; a 3D texture becomes a stack of slices in
//                      one 2D texture, sampled by a helper that mixes between two slices. Sample/SampleLevel
//                      become texture2D/textureCube/texture2DLod.
//   V2P / VIn          the vertex shader's outputs become varyings (o.pos is gl_Position), its inputs attributes
//                      named attrN (a0..a15 would clash with the program's a0 register); the pixel shader reads
//                      the varyings. SV_VertexID becomes a ramp attribute the device feeds.
//   calls              clip(x) is if (x < 0) discard; saturate is a clamp macro; lerp is mix; rsqrt inversesqrt;
//                      mul(v, M) swaps to mul(M, v) — the row-major matrices are uploaded as they are, which
//                      makes GLSL read them transposed, and a swapped mul is the same product.
//   swizzles           dot(...).xxxx and Rcc(x).xxxx are scalar swizzles GLSL forbids: wrapped in vec4().
//                      (float4)(A < B) becomes a v4lt helper; (float4)scalar becomes vec4(scalar).
//   numbers            HLSL lets a float meet a bare int, GLSL does not: every int literal that is not an array
//                      index or an int's own becomes a float. The few that stay int (the loop counter, a0,
//                      Constant's bound) are hidden behind sentinels while that runs.
#include "hlsl2glsl.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <tuple>

namespace hlsl2glsl {
namespace {

void add(std::string & s, const char * format, ...) {
	char line[1024];
	va_list args;
	va_start(args, format);
	vsnprintf(line, sizeof line, format, args);
	va_end(args);
	s += line;
}

void replaceAll(std::string & s, const std::string & from, const std::string & to) {
	for (size_t at = s.find(from); at != std::string::npos; at = s.find(from, at + to.size()))
		s.replace(at, from.size(), to);
}

bool isIdent(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'; }
bool isDigit(char c) { return c >= '0' && c <= '9'; }
bool isSpace(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }

std::string trim(const std::string & s) {
	size_t a = 0, b = s.size();
	while (a < b && isSpace(s[a])) a++;
	while (b > a && isSpace(s[b - 1])) b--;
	return s.substr(a, b - a);
}

std::string stripComments(const std::string & s) {
	std::string out;
	for (size_t i = 0; i < s.size(); i++) {
		if (s[i] == '/' && i + 1 < s.size() && s[i + 1] == '/') {
			while (i < s.size() && s[i] != '\n') i++;
			continue;
		}
		out += s[i];
	}
	return out;
}

// The ')' that closes the '(' at open, and the arguments of the call that opens there.
size_t closeParen(const std::string & s, size_t open) {
	for (int depth = 0, i = int(open); i < int(s.size()); i++) {
		if (s[i] == '(') depth++;
		else if (s[i] == ')' && --depth == 0) return size_t(i);
	}
	return std::string::npos;
}

size_t openParenBack(const std::string & s, size_t close) {
	for (int depth = 0, i = int(close); i >= 0; i--) {
		if (s[i] == ')') depth++;
		else if (s[i] == '(' && --depth == 0) return size_t(i);
	}
	return std::string::npos;
}

std::vector<std::string> callArgs(const std::string & s, size_t open) {
	std::vector<std::string> args;
	size_t start = open + 1;
	for (int depth = 0, i = int(open); i < int(s.size()); i++) {
		if (s[i] == '(') depth++;
		else if (s[i] == ')') {
			if (--depth == 0) { args.push_back(s.substr(start, size_t(i) - start)); break; }
		} else if (s[i] == ',' && depth == 1) {
			args.push_back(s.substr(start, size_t(i) - start));
			start = size_t(i) + 1;
		}
	}
	return args;
}

// Sentinels: pieces of text the number pass must not touch. Each is \x01 <letter> \x01.
struct Guard {
	std::vector<std::string> kept;
	std::string hide(std::string & s, const std::string & from, const std::string & to) {
		std::string mark = "\x01" + std::string(1, char('A' + kept.size())) + "\x01";
		kept.push_back(to);
		replaceAll(s, from, mark);
		return mark;
	}
	void restore(std::string & s) {
		for (size_t i = 0; i < kept.size(); i++)
			replaceAll(s, "\x01" + std::string(1, char('A' + i)) + "\x01", kept[i]);
	}
};

// ---- the cbuffer ------------------------------------------------------------------------------------------

// The members between a cbuffer's braces: "float4 a, b;", "float4 a[N];", "row_major float4x4 m;", and the one
// struct array. Returns their GLSL declarations and records where each sits in the blob.
bool parseCbuffer(const std::string & body, Program & p, std::string & decls,
                  std::vector<std::tuple<std::string, std::vector<std::string>>> & structs) {
	uint32_t offset = 0;
	size_t i = 0;
	while (i < body.size()) {
		while (i < body.size() && isSpace(body[i])) i++;
		if (i >= body.size()) break;
		if (body.compare(i, 6, "struct") == 0) {
			size_t brace = body.find('{', i), end = body.find('}', brace), semi = body.find(';', end);
			if (brace == std::string::npos || end == std::string::npos || semi == std::string::npos) return false;
			std::string inner = stripComments(body.substr(brace + 1, end - brace - 1));
			std::vector<std::string> members;
			size_t at = 0;
			while (at < inner.size()) {
				size_t semi2 = inner.find(';', at);
				std::string line = trim(inner.substr(at, semi2 - at));
				at = semi2 == std::string::npos ? inner.size() : semi2 + 1;
				if (line.empty()) continue;
				if (line.rfind("float4 ", 0) != 0) return false;
				for (size_t name = line.find_first_not_of(" ,", 7); name != std::string::npos; ) {
					size_t stop = line.find(',', name);
					if (stop == std::string::npos || stop > line.size()) stop = line.size();
					std::string one = trim(line.substr(name, stop - name));
					if (one.find('[') == std::string::npos) members.push_back(one);
					name = stop == line.size() ? std::string::npos : stop + 1;
				}
			}
			std::string tail = trim(body.substr(end + 1, semi - end - 1));
			size_t bracket = tail.find('[');
			if (members.empty() || bracket == std::string::npos) return false;
			std::string name = trim(tail.substr(0, bracket));
			uint32_t count = uint32_t(atoi(tail.c_str() + bracket + 1));
			add(decls, "uniform vec4 %sFlat[%u];\n", name.c_str(), count * uint32_t(members.size()));
			p.constants.push_back({name + "Flat", offset, count * uint32_t(members.size()), false});
			offset += 16 * count * uint32_t(members.size());
			structs.push_back(std::make_tuple(name, members));
			i = semi + 1;
			continue;
		}
		size_t semi = body.find(';', i);
		if (semi == std::string::npos) return false;
		std::string decl = trim(body.substr(i, semi - i));
		i = semi + 1;
		if (decl.empty()) continue;
		bool matrix = decl.rfind("row_major float4x4 ", 0) == 0;
		std::string rest;
		if (matrix) rest = decl.substr(19);
		else if (decl.rfind("float4 ", 0) == 0) rest = decl.substr(7);
		else return false;
		size_t at = 0;
		while (at < rest.size()) {
			size_t comma = rest.find(',', at);
			std::string one = trim(rest.substr(at, comma == std::string::npos ? std::string::npos : comma - at));
			at = comma == std::string::npos ? rest.size() : comma + 1;
			if (one.empty()) continue;
			uint32_t count = 1;
			size_t bracket = one.find('[');
			if (bracket != std::string::npos) {
				count = uint32_t(atoi(one.c_str() + bracket + 1));
				one = trim(one.substr(0, bracket));
			}
			if (count == 1) add(decls, "uniform %s %s;\n", matrix ? "mat4" : "vec4", one.c_str());
			else add(decls, "uniform %s %s[%u];\n", matrix ? "mat4" : "vec4", one.c_str(), count);
			p.constants.push_back({one, offset, count * (matrix ? 4u : 1u), matrix});
			offset += 16 * count * (matrix ? 4u : 1u);
		}
	}
	return true;
}

// lights[N].member -> lightsFlat[N * members + member].
void flattenStructs(std::string & s, const std::vector<std::tuple<std::string, std::vector<std::string>>> & structs) {
	for (auto & entry : structs) {
		const std::string & name = std::get<0>(entry);
		const std::vector<std::string> & members = std::get<1>(entry);
		for (size_t at = 0; (at = s.find(name + "[", at)) != std::string::npos; ) {
			size_t index = at + name.size() + 1, bracket = s.find(']', index);
			if (bracket == std::string::npos) break;
			bool numeric = bracket > index;
			for (size_t k = index; k < bracket && numeric; k++) numeric = isDigit(s[k]);
			if (!numeric || s.compare(bracket + 1, 1, ".") != 0) { at = bracket; continue; }
			uint32_t element = uint32_t(atoi(s.c_str() + index));
			size_t from = bracket + 2, to = from;
			while (to < s.size() && isIdent(s[to])) to++;
			std::string member = s.substr(from, to - from);
			int which = -1;
			for (size_t m = 0; m < members.size(); m++)
				if (members[m] == member) which = int(m);
			if (which < 0) { at = to; continue; }
			std::string repl = name + "Flat[" + std::to_string(element * uint32_t(members.size()) + which) + "]";
			s.replace(at, to - at, repl);
			at += repl.size();
		}
	}
}

// ---- the pieces of the dialect ------------------------------------------------------------------------------

// dot(...).xxxx, Rcc(...).xxxx, dotN.xxx and (dot(...) + B.w).xxxx: scalar swizzles GLSL has no notion of.
void scalarSwizzles(std::string & s) {
	for (size_t at = 0; (at = s.find(".xxx", at)) != std::string::npos; ) {
		int parts = s.compare(at, 5, ".xxxx") == 0 ? 4 : 3;
		if (at == 0) { at += parts; continue; }
		size_t word, close = at - 1;
		if (s[close] == ')') {
			size_t open = openParenBack(s, close);
			if (open == std::string::npos) { at += parts; continue; }
			word = open;
			while (word && isIdent(s[word - 1])) word--;
			std::string fn = s.substr(word, open - word);
			if (!(fn.empty() || fn == "dot" || fn == "Rcc")) { at += parts; continue; }
		} else if (isIdent(s[close])) {
			word = close;
			while (word && isIdent(s[word - 1])) word--;
			std::string ident = s.substr(word, close - word + 1);
			if (ident.rfind("dot", 0) != 0) { at += parts; continue; }   // the floats the dot stages name dotN
		} else { at += parts; continue; }
		std::string expr = s.substr(word, at - word);
		std::string repl = "vec" + std::to_string(parts) + "(" + expr + ")";
		s.replace(word, at + parts + 1 - word, repl);   // the dot and its x's, all of them
		at = word + repl.size();
	}
}

// (float4)X and (int)X: the cast of a primary expression, which GLSL writes as a constructor call around it.
// The comparisons (float4)(A < B) came earlier as their own rewrite; what is left is a call or a name.
void casts(std::string & s) {
	static const struct { const char * from, * to; } Casts[] = { { "(float4)", "vec4" }, { "(int)", "int" } };
	for (const auto & c : Casts) {
		size_t len = strlen(c.from);
		for (size_t at = 0; (at = s.find(c.from, at)) != std::string::npos; ) {
			size_t operand = at + len;
			while (operand < s.size() && isSpace(s[operand])) operand++;
			size_t end = operand;
			if (end < s.size() && s[end] == '(') end = closeParen(s, end) + 1;
			else {
				while (end < s.size() && isIdent(s[end])) end++;
				size_t call = end;
				while (call < s.size() && isSpace(s[call])) call++;
				if (call < s.size() && s[call] == '(') end = closeParen(s, call) + 1;
				if (end < s.size() && s[end] == '.')   // a swizzle on the cast operand: (int)alphaReference.x
					while (end < s.size() && strchr("xyzwrgba", s[end])) end++;
			}
			if (end == operand || end == std::string::npos) { at += len; continue; }
			std::string repl = std::string(c.to) + "(" + s.substr(operand, end - operand) + ")";
			s.replace(at, end - at, repl);
			at += repl.size();
		}
	}
}

// mul(v, M) -> (M * v): the row-major matrices are uploaded as they are, so GLSL reads each one transposed, and
// the swapped product of the native operator is the same. (GLSL ES 1.00 has mul, but not every compiler ships it.)
void swapMul(std::string & s) {
	for (size_t at = 0; (at = s.find("mul(", at)) != std::string::npos; ) {
		size_t open = at + 3, close = closeParen(s, open);
		if (close == std::string::npos) break;
		std::vector<std::string> args = callArgs(s, open);
		if (args.size() == 2) {
			std::string repl = "(" + args[1] + " * " + args[0] + ")";
			s.replace(at, close - at + 1, repl);
			at += repl.size();
		} else at = close;
	}
}

void clipCalls(std::string & s) {
	for (size_t at = 0; (at = s.find("clip(", at)) != std::string::npos; ) {
		size_t close = closeParen(s, at + 4);
		if (close == std::string::npos) break;
		std::string arg = s.substr(at + 5, close - at - 5);
		std::string repl = "if ((" + arg + ") < 0.0) discard;";
		s.replace(at, close - at + 1, repl);
		at += repl.size();
	}
}

// texture.Sample(sampler, uv) and texture.SampleLevel(sampler, uv, 0), for any name the source gave them.
void sampleCalls(std::string & s, const Program & p) {
	for (size_t at = 0; (at = s.find(".Sample", at)) != std::string::npos; ) {
		size_t start = at;
		while (start && isIdent(s[start - 1])) start--;
		bool level = s.compare(at, 13, ".SampleLevel(") == 0;
		size_t open = at + (level ? 12 : 7);
		if (open >= s.size() || s[open] != '(') { at += 7; continue; }
		size_t close = closeParen(s, open);
		if (close == std::string::npos) break;
		std::vector<std::string> args = callArgs(s, open);
		if (args.size() < 2) { at = close; continue; }
		std::string tex = s.substr(start, at - start);
		int kind = 2, stage = tex.size() && isDigit(tex[tex.size() - 1]) ? tex[tex.size() - 1] - '0' : 0;
		for (const Texture & t : p.textures)
			if (t.name == tex) kind = t.kind, stage = t.stage;
		std::string repl;
		if (level) repl = "texture2DLod(" + tex + ", " + args[1] + ", 0.0)";
		else if (kind == 6) repl = "textureCube(" + tex + ", " + args[1] + ")";
		else if (kind == 3) repl = "sampleStacked" + std::to_string(stage) + "(" + args[1] + ")";
		else repl = "texture2D(" + tex + ", " + args[1] + ")";
		s.replace(start, close - start + 1, repl);
		at = start + repl.size();
	}
}

// Every int literal that is not an array index, part of an identifier or a float already becomes a float.
void floatify(std::string & s) {
	std::string out;
	int brackets = 0;
	for (size_t i = 0; i < s.size(); ) {
		char c = s[i];
		if (c == '\x01') { out += c; out += s[i + 1]; out += s[i + 2]; i += 3; continue; }
		if (c == '[') brackets++;
		else if (c == ']') brackets--;
		else if (isDigit(c) && !(i && (isIdent(s[i - 1]) || s[i - 1] == '.' ||
		                                ((s[i - 1] == 'e' || s[i - 1] == 'E') && (i < 2 || (s[i - 2] != 'e' && s[i - 2] != 'E'))) ||
		                                ((s[i - 1] == '+' || s[i - 1] == '-') && i >= 2 && (s[i - 2] == 'e' || s[i - 2] == 'E'))))) {
			size_t j = i;
			while (j < s.size() && isDigit(s[j])) j++;
			bool floaty = j < s.size() && (s[j] == '.' || s[j] == 'e' || s[j] == 'E' || s[j] == 'f');
			out.append(s, i, j - i);
			if (!brackets && !floaty) out += ".0";
			i = j;
			continue;
		}
		out += c;
		i++;
	}
	s = out;
}

// The '}' that closes the '{' at open.
size_t closeBrace(const std::string & s, size_t open) {
	for (int depth = 0, i = int(open); i < int(s.size()); i++) {
		if (s[i] == '{') depth++;
		else if (s[i] == '}' && --depth == 0) return size_t(i);
	}
	return std::string::npos;
}

// The declared textures and samplers, by any name: textureN in the emitter's shaders, t and s in the host's own.
// A 3D one becomes a stack of slices in one 2D texture, sampled by a helper that mixes between two of them; the
// device says how deep the stack is, and how high a texel, through the two uniforms the helper reads.
void scanTextures(std::string & s, Program & p) {
	static const struct { const char * decl; int kind; } Kinds[] =
		{ { "Texture2D ", 2 }, { "Texture3D ", 3 }, { "TextureCube ", 6 } };
	for (const auto & k : Kinds) {
		size_t len = strlen(k.decl);
		for (size_t at = 0; (at = s.find(k.decl, at)) != std::string::npos; ) {
			size_t name = at + len, end = name;
			while (end < s.size() && isIdent(s[end])) end++;
			std::string ident = s.substr(name, end - name);
			if (ident.empty() || s.compare(end, 13, " : register(t") != 0 || !isDigit(s[end + 13])) { at = end; continue; }
			int stage = s[end + 13] - '0';
			size_t semi = s.find(';', end);
			if (semi == std::string::npos) break;
			Texture t;
			t.name = ident; t.stage = stage; t.kind = k.kind;
			std::string to;
			if (k.kind == 3) {
				t.slices = ident + "_slices"; t.texel = ident + "_texel";
				add(to, "uniform sampler2D %s;\nuniform float %s;\nuniform float %s;\n",
				    ident.c_str(), t.slices.c_str(), t.texel.c_str());
				add(to, "vec4 sampleStacked%d(vec3 uvw) {\n"
				    "\tfloat slice = uvw.z * (%s - 1.0);\n"
				    "\tfloat below = floor(slice), f = slice - below;\n"
				    "\tfloat v = clamp(uvw.y, %s, 1.0 - %s);\n"
				    "\tvec4 a = texture2D(%s, vec2(uvw.x, (below + v) / %s));\n"
				    "\tvec4 b = texture2D(%s, vec2(uvw.x, (below + 1.0 + v) / %s));\n"
				    "\treturn mix(a, b, f);\n}\n", stage, t.slices.c_str(), t.texel.c_str(), t.texel.c_str(),
				    ident.c_str(), t.slices.c_str(), ident.c_str(), t.slices.c_str());
			} else add(to, "uniform %s %s;", k.kind == 6 ? "samplerCube" : "sampler2D", ident.c_str());
			p.textures.push_back(t);
			s.replace(at, semi + 1 - at, to);
			at += to.size();
		}
	}
	for (size_t at = 0; (at = s.find("SamplerState ")) != std::string::npos; ) {
		size_t semi = s.find(';', at);
		if (semi == std::string::npos) break;
		s.erase(at, semi + 1 - at);
	}
}

// The pixel main's returns: GLSL ES 1 has no return from a void main, so each one assigns gl_FragColor. Only
// main's: a Fetch helper's own returns stay.
void pixelReturns(std::string & s) {
	size_t at = s.find("void main() {");
	if (at == std::string::npos) return;
	size_t close = closeBrace(s, at + 12);
	if (close == std::string::npos) return;
	for (size_t r = s.find("return", at); r != std::string::npos && r < close; ) {
		s.replace(r, 6, "gl_FragColor =");
		close += 8;
		r = s.find("return", r + 14);
	}
}

// "float4 colour = X;" -> "float4 colour = toV4(X);": the stage operations hand colour and alpha whatever
// width their inputs had — a float3 or a float where HLSL quietly widens, where GLSL wants it written out.
void wrapInit(std::string & s, const char * decl) {
	size_t len = strlen(decl);
	for (size_t at = 0; (at = s.find(decl, at)) != std::string::npos; ) {
		size_t value = at + len, semi = value;
		for (int depth = 0; semi < s.size() && !(s[semi] == ';' && depth == 0); semi++) {
			if (s[semi] == '(') depth++;
			else if (s[semi] == ')') depth--;
		}
		s.insert(semi, ")");
		s.insert(value, "toV4(");
		at = semi + 2;
	}
}

}  // namespace

Program Translate(const std::string & source, bool vertex) {
	Program p;
	std::string s = source;
	Guard guard;

	// ---- the cbuffer: uniforms, and where each member sits in the blob. The host's own helpers have none. ----
	size_t cb = s.find("cbuffer ");
	std::string decls;
	if (cb != std::string::npos) {
		size_t open = s.find('{', cb), close = s.find("};", open);
		if (open == std::string::npos || close == std::string::npos) { p.error = "unterminated cbuffer"; return p; }
		std::string body = stripComments(s.substr(open + 1, close - open - 1));
		std::vector<std::tuple<std::string, std::vector<std::string>>> structs;
		if (!parseCbuffer(body, p, decls, structs)) { p.error = "cbuffer member I did not expect"; return p; }
		s.erase(cb, close + 2 - cb);
		flattenStructs(s, structs);
	}

	// ---- textures and samplers ----
	scanTextures(s, p);

	// ---- V2P: the vertex shader's outputs, which the pixel shader reads: varyings, and gl_Position ----
	struct Member { std::string type, name; bool position; };
	std::vector<Member> members;
	std::string varyings;
	size_t v2p = s.find("struct V2P");
	if (v2p != std::string::npos) {
		size_t brace = s.find('{', v2p), end = s.find("};", brace);
		if (brace == std::string::npos || end == std::string::npos) { p.error = "unterminated V2P"; return p; }
		std::string body = s.substr(brace + 1, end - brace - 1);
		size_t at = 0;
		while (at < body.size()) {
			size_t semi = body.find(';', at);
			std::string line = trim(body.substr(at, semi == std::string::npos ? std::string::npos : semi - at));
			at = semi == std::string::npos ? body.size() : semi + 1;
			if (line.empty()) continue;
			size_t colon = line.find(':');
			std::string semantic = trim(line.substr(colon + 1));
			std::string head = trim(line.substr(0, colon));
			size_t space = head.find_last_of(" \t");
			Member m;
			m.type = head.substr(0, space), m.name = trim(head.substr(space + 1));
			m.position = semantic.find("SV_Position") != std::string::npos;
			if (m.type == "float4") m.type = "vec4";
			else if (m.type == "float3") m.type = "vec3";
			else if (m.type == "float2") m.type = "vec2";
			else if (m.type != "float") { p.error = "V2P member of a type I did not expect"; return p; }
			members.push_back(m);
		}
		s.erase(v2p, end + 2 - v2p);
	}
	for (const Member & m : members)
		if (!m.position) add(varyings, "varying %s v_%s;\n", m.type.c_str(), m.name.c_str());

	// ---- VIn: the vertex shader's inputs ----
	std::string attrs;
	if (vertex) {
		size_t vin = s.find("struct VIn {");
		if (vin != std::string::npos) {
			size_t end = s.find("};", vin);
			std::string body = s.substr(vin + 12, end - vin - 12);
			for (int n = 0; n < 16; n++) {
				char probe[48];
				snprintf(probe, sizeof probe, "float4 a%d : ATTR%d;", n, n);
				if (body.find(probe) != std::string::npos) {
					p.attributes |= uint16_t(1 << n);
					add(attrs, "attribute vec4 attr%d;\n", n);
				}
			}
			if (body.find("SV_VertexID") != std::string::npos) { p.vertexId = true; attrs += "attribute float aVertexId;\n"; }
			s.erase(vin, end + 2 - vin);
			for (int n = 0; n < 16; n++) {
				char from[16], to[16];
				snprintf(from, sizeof from, "i.a%d", n);
				snprintf(to, sizeof to, "attr%d", n);
				replaceAll(s, from, to);
			}
			replaceAll(s, "i.id", "aVertexId");
		}
	}

	// ---- main, and the struct it used to return ----
	if (vertex) {
		if (s.find("V2P main(VIn i) {") == std::string::npos &&
		    s.find("V2P main(uint id : SV_VertexID) {") == std::string::npos) {
			p.error = "vertex main I did not expect"; return p;
		}
		replaceAll(s, "V2P main(VIn i) {", "void main() {");
		if (s.find("V2P main(uint id : SV_VertexID) {") != std::string::npos) {
			replaceAll(s, "V2P main(uint id : SV_VertexID) {", "void main() {");
			p.vertexId = true;
			attrs += "attribute float aVertexId;\n";
			// the two bits of the id that pick the corner of the big triangle, without the int ops a float cannot do
			replaceAll(s, "float2((id << 1) & 2, id & 2)", "float2(mod(aVertexId, 2) * 2, floor(mod(aVertexId, 4) * 0.5) * 2)");
		}
		replaceAll(s, "V2P o;", "");
		for (const Member & m : members)
			replaceAll(s, "o." + m.name, m.position ? "gl_Position" : "v_" + m.name);
		replaceAll(s, "return o;", "return;");
	} else {
		if (s.find("float4 main(V2P i) : SV_Target {") == std::string::npos) {
			p.error = "pixel main I did not expect"; return p;
		}
		replaceAll(s, "float4 main(V2P i) : SV_Target {", "void main() {");
		for (const Member & m : members)
			if (!m.position) replaceAll(s, "i." + m.name, "v_" + m.name);
		pixelReturns(s);
	}

	// ---- calls and casts ----
	replaceAll(s, "[unroll] ", "");
	replaceAll(s, "lerp(", "mix(");
	replaceAll(s, "rsqrt(", "inversesqrt(");
	replaceAll(s, "return r.xxxx;", "return vec4(r);");
	replaceAll(s, "(float4)(A < B)", "v4lt(A, B)");
	replaceAll(s, "(float4)(A >= B)", "v4ge(A, B)");
	replaceAll(s, "int a = (int)round(saturate(result.a) * 255), r = (int)alphaReference.x;",
	           "int a = int(floor(saturate(result.a) * 255.0)), r = int(alphaReference.x);");
	replaceAll(s, "float a = k * 0.785398, b = a + 0.392699;", "float a = float(k) * 0.785398, b = a + 0.392699;");
	for (size_t at = 0; (at = s.find("(float3x3)")) != std::string::npos; ) {
		size_t to = at + 10;
		while (to < s.size() && isIdent(s[to])) to++;
		s.replace(at, to - at, "mat3(" + s.substr(at + 10, to - at - 10) + ")");
		at += 6;
	}
	casts(s);
	clipCalls(s);
	sampleCalls(s, p);
	scalarSwizzles(s);
	swapMul(s);
	// the fixed function's local named clip: some compilers treat that name as the desktop clip() built-in
	replaceAll(s, "float4 clip = ", "float4 clipPos = ");
	replaceAll(s, "clip.", "clipPos.");
	// a vector started from a bare 0: HLSL widens it, GLSL wants the constructor written
	replaceAll(s, "float4 zero = 0,", "float4 zero = float4(0),");
	replaceAll(s, "float4 c0, c1, v1r0 = 0, efProduct = 0;", "float4 c0, c1, v1r0 = float4(0), efProduct = float4(0);");
	replaceAll(s, "float4 current = v0, temporary = 0;", "float4 current = v0, temporary = float4(0);");
	replaceAll(s, "float3 specular = 0;", "float3 specular = float3(0);");
	wrapInit(s, "float4 colour = ");
	wrapInit(s, "float4 alpha = ");

	// ---- the numbers ----
	// Constant's bound and its a0 offsets, the loop counter and a0's own start: int, and staying int.
	{
		size_t at = s.find("float4 Constant(int index) { return (index < 0 || index > ");
		if (at != std::string::npos) {
			size_t digits = at + strlen("float4 Constant(int index) { return (index < 0 || index > ");
			size_t end = s.find(") ? float4(0,0,0,0) : c[index]; }", digits);
			if (end == std::string::npos) { p.error = "Constant() is not what it was"; return p; }
			std::string bound = s.substr(digits, end - digits);
			guard.hide(s, s.substr(at, end + strlen(") ? float4(0,0,0,0) : c[index]; }") - at),
			           "vec4 Constant(int index) { return (index < 0 || index > " + bound + ") ? vec4(0.0, 0.0, 0.0, 0.0) : c[index]; }");
		}
		guard.hide(s, "for (int k = 0; k < 8; k++)", "for (int k = 0; k < 8; k++)");
		guard.hide(s, "int a0 = 0;", "int a0 = 0;");
		for (size_t at2 = 0; (at2 = s.find("Constant(", at2)) != std::string::npos; ) {
			size_t digits = at2 + 9, plus = digits;
			while (plus < s.size() && isDigit(s[plus])) plus++;
			if (s.compare(plus, 6, " + a0)") == 0)
				guard.hide(s, s.substr(at2, plus + 6 - at2), "Constant(" + s.substr(digits, plus - digits) + " + a0)");
			else at2 = digits;
		}
	}
	replaceAll(s, "float4", "vec4");
	replaceAll(s, "float3", "vec3");
	replaceAll(s, "float2", "vec2");
	floatify(s);
	guard.restore(s);

	// ---- the head: precision, the in and out, the uniforms, the helpers ----
	std::string head = "precision highp float;\nprecision highp int;\n#define saturate(x) clamp(x, 0.0, 1.0)\n";
	head += varyings;
	if (vertex) {
		head += attrs;
		head += "vec4 v4lt(vec4 a, vec4 b) { return vec4(float(a.x < b.x), float(a.y < b.y), float(a.z < b.z), float(a.w < b.w)); }\n";
		head += "vec4 v4ge(vec4 a, vec4 b) { return vec4(float(a.x >= b.x), float(a.y >= b.y), float(a.z >= b.z), float(a.w >= b.w)); }\n";
	} else {
		head += "vec4 toV4(vec4 v) { return v; }\nvec4 toV4(vec3 v) { return vec4(v, 0.0); }\nvec4 toV4(float v) { return vec4(v); }\n";
	}
	head += decls;

	p.glsl = head + s;
	p.ok = true;
	return p;
}

}  // namespace hlsl2glsl

#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>









namespace sigscan {

	struct Token {
		enum class Kind : uint8_t { Literal, Wildcard, RipRelative, CaptureU32 };
		Kind kind;
		uint8_t literal;
		uint8_t size;
		int addend;
	};

	struct Match {
		bool found = false;
		uintptr_t address = 0;
		uintptr_t ripTarget = 0;
		uint32_t value = 0;
	};

	inline bool IsSpace(char c) {
		return c == ' ' || c == '\t' || c == '\n' || c == '\r';
	}

	inline int HexDigit(char c) {
		if (c >= '0' && c <= '9')
			return c - '0';
		if (c >= 'a' && c <= 'f')
			return c - 'a' + 10;
		if (c >= 'A' && c <= 'F')
			return c - 'A' + 10;
		return -1;
	}

	inline bool ParsePattern(const char* pattern, std::vector<Token>& tokens) {
		tokens.clear();
		if (pattern == nullptr)
			return false;

		const char* p = pattern;
		while (*p != '\0') {
			while (*p != '\0' && IsSpace(*p))
				++p;
			if (*p == '\0')
				break;

			if (p[0] == '$' && p[1] == '{') {
				const char* end = std::strchr(p, '}');
				if (end == nullptr)
					return false;
				const std::string inner(p + 2, end);
				if (inner.empty()) {
					tokens.push_back({ Token::Kind::Wildcard, 0, 4, 0 });
				}
				else if (inner == "'") {
					tokens.push_back({ Token::Kind::RipRelative, 0, 4, 0 });
				}
				else if (inner == "[8]'") {
					tokens.push_back({ Token::Kind::RipRelative, 0, 4, 8 });
				}
				else {
					return false;
				}
				p = end + 1;
				continue;
			}

			if (p[0] == 'u' && p[1] == '4' && (p[2] == '\0' || IsSpace(p[2]))) {
				tokens.push_back({ Token::Kind::CaptureU32, 0, 4, 0 });
				p += 2;
				continue;
			}

			if (p[0] == '?' && (p[1] == '\0' || IsSpace(p[1]))) {
				tokens.push_back({ Token::Kind::Wildcard, 0, 1, 0 });
				p += 1;
				continue;
			}

			if (p[0] == '\0' || p[1] == '\0')
				return false;
			const int hi = HexDigit(p[0]);
			const int lo = HexDigit(p[1]);
			if (hi < 0 || lo < 0)
				return false;
			tokens.push_back({ Token::Kind::Literal, static_cast<uint8_t>((hi << 4) | lo), 1, 0 });
			p += 2;
		}
		return !tokens.empty();
	}

	inline bool MatchAt(const uint8_t* data, size_t size, size_t index, uintptr_t baseVa,
		const std::vector<Token>& tokens, Match& out) {
		size_t off = 0;
		Match result;
		result.address = baseVa + index;
		for (const Token& token : tokens) {
			if (index + off + token.size > size)
				return false;
			switch (token.kind) {
			case Token::Kind::Literal:
				if (data[index + off] != token.literal)
					return false;
				break;
			case Token::Kind::Wildcard:
				break;
			case Token::Kind::RipRelative: {
				int32_t disp = 0;
				std::memcpy(&disp, data + index + off, sizeof(disp));
				result.ripTarget = baseVa + index + off + 4 + static_cast<intptr_t>(disp) + token.addend;
				break;
			}
			case Token::Kind::CaptureU32: {
				uint32_t value = 0;
				std::memcpy(&value, data + index + off, sizeof(value));
				result.value = value;
				break;
			}
			}
			off += token.size;
		}
		result.found = true;
		out = result;
		return true;
	}

	inline Match ScanBuffer(const uint8_t* data, size_t size, uintptr_t baseVa, const std::vector<Token>& tokens) {
		Match result;
		if (data == nullptr || tokens.empty())
			return result;

		size_t patternLength = 0;
		for (const Token& token : tokens)
			patternLength += token.size;
		if (patternLength == 0 || size < patternLength)
			return result;

		const size_t lastStart = size - patternLength;
		size_t i = 0;
		if (tokens[0].kind == Token::Kind::Literal) {
			const uint8_t first = tokens[0].literal;
			while (i <= lastStart) {
				const void* found = std::memchr(data + i, first, lastStart - i + 1);
				if (found == nullptr)
					break;
				i = static_cast<size_t>(static_cast<const uint8_t*>(found) - data);
				if (MatchAt(data, size, i, baseVa, tokens, result))
					return result;
				++i;
			}
			return result;
		}

		for (; i <= lastStart; ++i) {
			if (MatchAt(data, size, i, baseVa, tokens, result))
				return result;
		}
		return result;
	}

	inline Match ScanBuffer(const uint8_t* data, size_t size, uintptr_t baseVa, const char* pattern) {
		std::vector<Token> tokens;
		if (!ParsePattern(pattern, tokens))
			return Match{};
		return ScanBuffer(data, size, baseVa, tokens);
	}

}

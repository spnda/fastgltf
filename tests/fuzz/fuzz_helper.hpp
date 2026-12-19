#ifndef FUZZ_HELPER_HPP
#define FUZZ_HELPER_HPP

#include <cstdio>
#include <cstdlib>

#include <fastgltf/error.hpp>

namespace fuzz_helper {
	constexpr fastgltf::Error toError(const fastgltf::Error error) noexcept {
		return error;
	}

	template <typename T>
	constexpr fastgltf::Error toError(const fastgltf::Expected<T>& expected) noexcept {
		return expected.error();
	}
} // namespace fuzz_helper

#define FUZZ_CHECK(cond) \
	do { \
		if (!(cond)) { \
			std::fprintf(stderr, "FUZZ_CHECK failed (%s:%d): %s\n", __FILE__, __LINE__, #cond); \
			std::abort(); \
		} \
	} while (0)

#define FUZZ_CHECK_MSG(cond, fmt, ...) \
	do { \
		if (!(cond)) { \
			std::fprintf(stderr, "FUZZ_CHECK failed (%s:%d): %s — " fmt "\n", __FILE__, __LINE__, #cond, __VA_ARGS__); \
			std::abort(); \
		} \
	} while (0)

#define FUZZ_CHECK_OK(expr) \
	do { \
		const auto& _fuzz_res = (expr); \
		const auto _fuzz_err = ::fuzz_helper::toError(_fuzz_res); \
		if (_fuzz_err != fastgltf::Error::None) { \
			const auto _fuzz_name = fastgltf::getErrorName(_fuzz_err); \
			const auto _fuzz_msg = fastgltf::getErrorMessage(_fuzz_err); \
			std::fprintf(stderr, "FUZZ_CHECK_OK failed (%s:%d): %s -> %.*s (%.*s)\n", \
				__FILE__, __LINE__, #expr, \
				static_cast<int>(_fuzz_name.size()), _fuzz_name.data(), \
				static_cast<int>(_fuzz_msg.size()), _fuzz_msg.data()); \
			std::abort(); \
		} \
	} while (0)

#endif

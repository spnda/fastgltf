#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <span>
#include <type_traits>
#include <vector>

#include <fastgltf/core.hpp>
#include <fastgltf/tools.hpp>

#include "fuzz_helper.hpp"

namespace {
constexpr std::size_t kMaxTotalBytes = 1u << 20;
constexpr std::size_t kMaxFullProbeCount = 256;
// shortcut: cap scene traversal at 1024 nodes while iterateSceneNodes is recursive; remove once it is iterative.
constexpr std::size_t kMaxSceneNodes = 1024;

bool bufferLoaded(const fastgltf::Asset& asset, std::size_t bufferViewIdx) {
	const auto bi = asset.bufferViews[bufferViewIdx].bufferIndex;
	return fastgltf::internal::getLoadedBufferBytes(asset.buffers[bi].data).has_value();
}

bool accessorReadable(const fastgltf::Asset& asset, const fastgltf::Accessor& acc) {
	if (acc.bufferViewIndex && !bufferLoaded(asset, *acc.bufferViewIndex))
		return false;
	if (acc.sparse) {
		if (!bufferLoaded(asset, acc.sparse->indicesBufferView) ||
			!bufferLoaded(asset, acc.sparse->valuesBufferView))
			return false;
	}
	return true;
}

template <typename A, typename B>
bool sameBytes(const A& a, const B& b) noexcept {
	static_assert(sizeof(A) == sizeof(B));
	return std::memcmp(&a, &b, sizeof(A)) == 0;
}

// Poison output buffers so missing or truncated zero-fills cannot hide behind default-zeroed memory.
template <typename T>
std::vector<T> poisonedVector(std::size_t count) {
	std::vector<T> out(count);
	std::memset(out.data(), 0xA5, out.size() * sizeof(T));
	return out;
}

template <typename T>
void readAll(const fastgltf::Asset& asset, const fastgltf::Accessor& acc, std::size_t& remainingBytes) {
	using Traits = fastgltf::ElementTraits<T>;
	using ComponentT = typename Traits::component_type;
	constexpr auto numComp = fastgltf::getNumComponents(Traits::type);
	static_assert(std::is_trivially_copyable_v<T> && sizeof(T) == numComp * sizeof(ComponentT));

	if (acc.count > remainingBytes / sizeof(T)) {
		volatile std::uint8_t byteSink = 0;
		for (const std::size_t idx : { std::size_t { 0 }, acc.count / 2, acc.count - 1 }) {
			const T elem = fastgltf::getAccessorElement<T>(asset, acc, idx);
			std::uint8_t firstByte = 0;
			std::memcpy(&firstByte, &elem, 1);
			byteSink = static_cast<std::uint8_t>(byteSink ^ firstByte);
		}
		return;
	}
	remainingBytes -= acc.count * sizeof(T);

	auto out = poisonedVector<T>(acc.count);
	fastgltf::copyFromAccessor<T>(asset, acc, out.data());

	// Ground-truth oracle: a bufferless non-sparse accessor must be all zero bytes.
	if (!acc.bufferViewIndex && !acc.sparse) {
		const auto bytes = std::as_bytes(std::span(out));
		FUZZ_CHECK_MSG(std::ranges::all_of(bytes, [](std::byte b) { return b == std::byte { 0 }; }),
			"bufferless accessor not all-zero for count=%zu", acc.count);
	}

	// Callback iterateAccessorWithIndex must visit 0..count-1 and match copyFromAccessor.
	std::size_t visited = 0;
	fastgltf::iterateAccessorWithIndex<T>(asset, acc, [&](const T& elem, std::size_t idx) {
		FUZZ_CHECK_MSG(idx == visited && visited < acc.count,
			"iterateAccessorWithIndex bad index=%zu expected=%zu count=%zu", idx, visited, acc.count);
		FUZZ_CHECK_MSG(sameBytes(elem, out[visited]),
			"iterateAccessorWithIndex/copyFromAccessor mismatch at index=%zu/%zu", visited, acc.count);
		++visited;
	});
	FUZZ_CHECK_MSG(visited == acc.count, "iterateAccessorWithIndex visited %zu != count=%zu", visited, acc.count);

	// Range-based IterableAccessor and iterator distance must match as well.
	auto range = fastgltf::iterateAccessor<T>(asset, acc);
	FUZZ_CHECK_MSG(std::distance(range.begin(), range.end()) == static_cast<std::ptrdiff_t>(acc.count),
		"IterableAccessor distance mismatch for count=%zu", acc.count);
	std::size_t rangeVisited = 0;
	for (const T& elem : range) {
		FUZZ_CHECK_MSG(rangeVisited < acc.count, "IterableAccessor visited past count=%zu", acc.count);
		FUZZ_CHECK_MSG(sameBytes(elem, out[rangeVisited]),
			"IterableAccessor/copyFromAccessor mismatch at index=%zu/%zu", rangeVisited, acc.count);
		++rangeVisited;
	}
	FUZZ_CHECK_MSG(rangeVisited == acc.count, "IterableAccessor visited %zu != count=%zu", rangeVisited, acc.count);

	// Exercise getAccessorElement (and sparse binary search) exhaustively for small accessors, or at edges/middle.
	auto checkGet = [&](std::size_t idx) {
		const T elem = fastgltf::getAccessorElement<T>(asset, acc, idx);
		FUZZ_CHECK_MSG(sameBytes(elem, out[idx]),
			"getAccessorElement/copyFromAccessor mismatch at index=%zu/%zu", idx, acc.count);
	};
	if (acc.count <= kMaxFullProbeCount) {
		for (std::size_t idx = 0; idx < acc.count; ++idx)
			checkGet(idx);
	} else {
		for (const std::size_t idx : { std::size_t { 0 }, acc.count / 2, acc.count - 1 })
			checkGet(idx);
	}

	// copyComponentsFromAccessor does not support sparse accessors.
	if (!acc.sparse) {
		auto compOut = poisonedVector<ComponentT>(acc.count * numComp);
		fastgltf::copyComponentsFromAccessor<ComponentT>(asset, acc, compOut.data());
		FUZZ_CHECK_MSG(std::memcmp(compOut.data(), out.data(), compOut.size() * sizeof(ComponentT)) == 0,
			"copyComponentsFromAccessor/copyFromAccessor mismatch for count=%zu", acc.count);
	}
}

template <typename T>
void readTypedAccessor(const fastgltf::Asset& asset, const fastgltf::Accessor& acc, std::size_t& remainingBytes) {
	switch (acc.type) {
		case fastgltf::AccessorType::Scalar: readAll<T>(asset, acc, remainingBytes); break;
		case fastgltf::AccessorType::Vec2: readAll<fastgltf::math::vec<T, 2>>(asset, acc, remainingBytes); break;
		case fastgltf::AccessorType::Vec3: readAll<fastgltf::math::vec<T, 3>>(asset, acc, remainingBytes); break;
		case fastgltf::AccessorType::Vec4: readAll<fastgltf::math::vec<T, 4>>(asset, acc, remainingBytes); break;
		case fastgltf::AccessorType::Mat2: readAll<fastgltf::math::mat<T, 2, 2>>(asset, acc, remainingBytes); break;
		case fastgltf::AccessorType::Mat3: readAll<fastgltf::math::mat<T, 3, 3>>(asset, acc, remainingBytes); break;
		case fastgltf::AccessorType::Mat4: readAll<fastgltf::math::mat<T, 4, 4>>(asset, acc, remainingBytes); break;
		default: break;
	}
}

void readAccessor(const fastgltf::Asset& asset, const fastgltf::Accessor& acc, std::size_t& remainingBytes) {
	if (acc.componentType == fastgltf::ComponentType::Double) {
		readTypedAccessor<double>(asset, acc, remainingBytes);
		return;
	}
	if (fastgltf::isFloatingPoint(acc.componentType) || acc.normalized) {
		readTypedAccessor<float>(asset, acc, remainingBytes);
		return;
	}
	// Match signed/unsigned integer families to avoid float-to-int overflow UB.
	switch (acc.componentType) {
		case fastgltf::ComponentType::Byte:
		case fastgltf::ComponentType::Short:
		case fastgltf::ComponentType::Int:
			readTypedAccessor<std::int32_t>(asset, acc, remainingBytes);
			break;
		case fastgltf::ComponentType::UnsignedByte:
		case fastgltf::ComponentType::UnsignedShort:
		case fastgltf::ComponentType::UnsignedInt:
			readTypedAccessor<std::uint32_t>(asset, acc, remainingBytes);
			break;
		case fastgltf::ComponentType::Int64:
			readTypedAccessor<std::int64_t>(asset, acc, remainingBytes);
			break;
		case fastgltf::ComponentType::UnsignedInt64:
			readTypedAccessor<std::uint64_t>(asset, acc, remainingBytes);
			break;
		default:
			break;
	}
}
} // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
	auto buffer = fastgltf::GltfDataBuffer::FromBytes(
		reinterpret_cast<const std::byte*>(data), size);
	FUZZ_CHECK_OK(buffer);

	auto options = fastgltf::Options::AllowDouble;
	if ((size & 1u) != 0)
		options |= fastgltf::Options::DecomposeNodeMatrices;
	constexpr auto all_extensions = ~fastgltf::Extensions::None;
	auto asset = fastgltf::Parser(all_extensions).loadGltf(buffer.get(), {}, options);
	if (asset.has_error())
		return 0;
	if (fastgltf::validate(asset.get()) != fastgltf::Error::None)
		return 0;

	std::size_t remainingBytes = kMaxTotalBytes;
	for (const auto& acc : asset->accessors) {
		if (!accessorReadable(asset.get(), acc))
			continue;
		readAccessor(asset.get(), acc, remainingBytes);
	}

	if (asset->nodes.size() <= kMaxSceneNodes) {
		volatile fastgltf::num sink = 0;
		for (std::size_t i = 0; i < asset->scenes.size(); ++i) {
			if (asset->scenes[i].nodeIndices.size() > kMaxSceneNodes)
				continue;
			fastgltf::iterateSceneNodes(asset.get(), i, fastgltf::math::nmat4x4(),
				[&](fastgltf::Node&, const fastgltf::math::nmat4x4& m) { sink = sink + m[0][0]; });
		}
	}
	return 0;
}

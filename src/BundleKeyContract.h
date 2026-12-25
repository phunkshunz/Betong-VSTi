#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace betong::bundle {
inline constexpr char legacyDomain[] = "BETONG-XL-v1:";
inline constexpr char bundleDomain[] = "MASKINHALLEN-LICENS-v1:";
inline constexpr std::size_t bundlePrefixBytes = 10;

// Pass uppercase Unicode codepoints, exactly as the canonical JUCE toUpperCase()
// loop does. Exclude anything outside ASCII A-Z/0-9 after canonical substitutions.
inline char normaliseCodepoint(std::uint32_t c) noexcept {
    if(c == 'I' || c == 'L') c = '1';
    else if(c == 'O') c = '0';
    if((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z')) return static_cast<char>(c);
    return 0;
}
inline int hexDigit(char c) noexcept {
    if(c >= '0' && c <= '9') return c-'0';
    if(c >= 'a' && c <= 'f') return c-'a'+10;
    if(c >= 'A' && c <= 'F') return c-'A'+10;
    return -1;
}
inline bool bundleDigestPresent(std::string_view hex, const std::uint8_t* pool, std::size_t count) noexcept {
    if(hex.size()!=64 || pool==nullptr) return false;
    std::array<std::uint8_t,bundlePrefixBytes> prefix {};
    for(std::size_t i=0;i<hex.size()/2;++i){
        const int hi=hexDigit(hex[i*2]),lo=hexDigit(hex[i*2+1]);
        if(hi<0 || lo<0) return false;
        if(i<prefix.size())prefix[i]=static_cast<std::uint8_t>((hi<<4)|lo);
    }
    for(std::size_t i=0;i<count;++i)
        if(std::equal(prefix.begin(),prefix.end(),pool+i*bundlePrefixBytes)) return true;
    return false;
}
template<class Range>
inline bool legacyDigestPresent(const Range& sortedPool,std::string_view digest){
    return std::binary_search(sortedPool.begin(),sortedPool.end(),digest);
}
} // namespace betong::bundle

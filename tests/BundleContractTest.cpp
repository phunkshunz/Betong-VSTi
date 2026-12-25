// Synthetic contract test only: no production pool, raw customer key, or unlock code.
#include "../src/BundleKeyContract.h"
#include <openssl/sha.h>
#include <cassert>
#include <cctype>
#include <iostream>
#include <string>
#include <vector>
#include <array>
using namespace betong::bundle;
static std::string hexSHA(std::string_view text){
    unsigned char sha[SHA256_DIGEST_LENGTH]; SHA256(reinterpret_cast<const unsigned char*>(text.data()),text.size(),sha);
    static const char* digits="0123456789abcdef"; std::string out;
    for(unsigned char c:sha){out += digits[c>>4];out += digits[c&15];}return out;
}
static std::string norm(std::string_view raw){
    std::string out;for(unsigned char c:raw)if(auto n=normaliseCodepoint(static_cast<unsigned char>(std::toupper(c))))out+=n;return out;
}
static std::array<std::uint8_t,bundlePrefixBytes> prefix(std::string_view hex){
    std::array<std::uint8_t,bundlePrefixBytes> p{};
    for(std::size_t i=0;i<p.size();++i)p[i]=static_cast<std::uint8_t>(hexDigit(hex[2*i])*16+hexDigit(hex[2*i+1]));
    return p;
}
int main(){
    // These synthetic fixture strings are not production entitlements.
    const std::string own="SYNTHETIC-XL-FIXTURE", raw="test-o1il-abc9-zzzz";
    const auto bundle=norm(raw); assert(bundle=="TEST0111ABC9ZZZZ" && bundle.size()==16);
    const auto bp=prefix(hexSHA(std::string(bundleDomain)+bundle));
    const auto ownDigest=hexSHA(std::string(legacyDomain)+own);
    const std::array<std::string_view,1> ownPool{ownDigest};
    auto ownValid=[&](std::string_view key){return legacyDigestPresent(ownPool,hexSHA(std::string(legacyDomain)+std::string(key)));};
    auto sharedValid=[&](std::string_view key){auto n=norm(key);return n.size()==16 && bundleDigestPresent(hexSHA(std::string(bundleDomain)+n),bp.data(),1);};
    assert(ownValid(own) && !sharedValid(own));
    assert(sharedValid(raw) && sharedValid("TEST-0111-ABC9-ZZZZ") && !ownValid(raw));
    assert(!ownValid("OTHER PRODUCT") && !sharedValid("TEST-0111-ABC9-ZZZY"));
    assert(!sharedValid(" ") && !sharedValid("TEST-0111-ABC9-ZZZ") && !sharedValid("TEST-0111-ABC9-ZZZZZ"));
    assert(!bundleDigestPresent(hexSHA(std::string("WRONG-DOMAIN:")+bundle),bp.data(),1));
    assert(!bundleDigestPresent("invalid",bp.data(),1));
    assert(!bundleDigestPresent(hexSHA(std::string(bundleDomain)+bundle),nullptr,1));
    assert(!bundleDigestPresent(hexSHA(std::string(bundleDomain)+bundle),bp.data(),0));
    // Legacy, share, explicit local forget state truth-table.
    auto startup=[](bool legacy,bool localBundle,bool shared,bool forget){return legacy||localBundle||(!forget&&shared);};
    assert(startup(true,false,false,false));
    assert(startup(false,true,false,false));
    assert(startup(false,false,true,false));
    assert(!startup(false,false,true,true));
    assert(!startup(false,false,false,false));
    assert(startup(true,false,true,true));
    std::cout << "Synthetic digest/normalisation/legacy + bundle/negative/local-forget regression PASS\n";
}

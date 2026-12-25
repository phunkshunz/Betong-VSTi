// Test actual JUCE normalisation/SHA against synthetic fixture pools only.
#include "../src/BundleEntitlement.h"
#include <iostream>
#include <stdexcept>
using namespace betong::bundle;
static void check(bool b){if(!b)throw std::runtime_error("Bundle contract regression");}
static std::string hex(const juce::String& s){return juce::SHA256(s.toUTF8(),(size_t)s.getNumBytesAsUTF8()).toHexString().toStdString();}
static std::array<uint8_t,bundlePrefixBytes> prefix(std::string_view s){std::array<uint8_t,bundlePrefixBytes> p{};for(size_t i=0;i<p.size();++i)p[i]=static_cast<uint8_t>(hexDigit(s[i*2])*16+hexDigit(s[i*2+1]));return p;}
int main(){
 const juce::String own="SYNTHETIC-XL-FIXTURE", raw="test-o1il-abc9-zzzz";
 const auto n=normaliseBundle(raw); check(n=="TEST0111ABC9ZZZZ" && n.length()==16);
 const auto ownDigest=hex(juce::String(legacyDomain)+own);
 const std::array<std::string_view,1> ownFixture{ownDigest};
 const auto bundleFixture=prefix(hex(juce::String(bundleDomain)+n));
 check(legacyDigestPresent(ownFixture,hex(juce::String(legacyDomain)+own.trim().toUpperCase())));
 check(!legacyDigestPresent(ownFixture,hex(juce::String(legacyDomain)+raw)));
 check(bundleDigestPresent(hex(juce::String(bundleDomain)+normaliseBundle("TEST-0111-ABC9-ZZZZ")),bundleFixture.data(),1));
 check(!bundleDigestPresent(hex(juce::String(bundleDomain)+normaliseBundle("TEST-0111-ABC9-ZZZY")),bundleFixture.data(),1));
 // The real production allowlists must reject the synthetic fixtures.
 check(!legacyValid(own) && !bundleValid(raw) && !bundleValid("") && !bundleValid("invalid test key"));
 const auto o=sharedOptions();check(o.applicationName=="MASKINHALLEN" && o.filenameSuffix==".settings");
 std::cout<<"Native JUCE synthetic legacy/bundle and actual production reject checks PASS\n";
}

#pragma once
#if BETONG_XL
#include <juce_cryptography/juce_cryptography.h>
#include <juce_data_structures/juce_data_structures.h>
#include "XLLicenceDigests.h"
#include "BundleKeyContract.h"
// This digest-only header is generated from the existing authorized common
// MASKINHALLEN pool by tools/import_bundle_digest_pool.py. No raw keys.
#include "BundleLicencePool.h"

namespace betong::bundle {
inline juce::String normaliseBundle(const juce::String& key){
    juce::String norm;
    for(auto c:key.toUpperCase()){
        const auto d=normaliseCodepoint(static_cast<std::uint32_t>(c));
        if(d)norm << juce::String::charToString(d);
    }
    return norm;
}
inline bool legacyValid(const juce::String& raw){
    const auto key=raw.trim().toUpperCase();
    if(key.isEmpty())return false;
    // Original 1.13.1 contract: full SHA-256, exact legacy normalisation.
    const auto payload=juce::String(legacyDomain)+key;
    const auto digest=juce::SHA256(payload.toUTF8(),(size_t)payload.getNumBytesAsUTF8()).toHexString();
    const auto ascii=digest.toStdString();
    return legacyDigestPresent(betong::xlDigests,std::string_view(ascii));
}
inline bool bundleValid(const juce::String& raw){
    const auto key=normaliseBundle(raw);
    if(key.length()!=16)return false;
    const auto payload=juce::String(bundleDomain)+key;
    const auto digest=juce::SHA256(payload.toUTF8(),(size_t)payload.getNumBytesAsUTF8()).toHexString();
    const auto ascii=digest.toStdString();
    static_assert(kBundleCount==3000,"Missing canonical bundle entries");
    static_assert(sizeof(kBundleDigests)==kBundleCount*bundlePrefixBytes,"Broken bundle digest pool");
    return bundleDigestPresent(ascii,kBundleDigests,kBundleCount);
}
inline juce::PropertiesFile::Options sharedOptions(){
    juce::PropertiesFile::Options o;
    o.applicationName="MASKINHALLEN";
#if JUCE_LINUX
    o.folderName=".config/Phunkshunz";
#else
    o.folderName="Phunkshunz";
#endif
    o.filenameSuffix=".settings";
    o.osxLibrarySubFolder="Application Support";
    return o;
}
inline bool sharedBundleValid(){
    juce::PropertiesFile shared(sharedOptions());
    const auto keys=juce::StringArray::fromLines(shared.getValue("licenser"));
    for(const auto& key:keys)if(key.isNotEmpty() && bundleValid(key))return true;
    return false;
}
inline bool rememberSharedBundle(const juce::String& key){
    if(!bundleValid(key))return false;
    // Same store and merge behaviour as the existing MASKINHALLEN machines.
    // Do not write a legacy product-specific key or remove another machine's key.
    juce::PropertiesFile shared(sharedOptions());
    auto keys=juce::StringArray::fromLines(shared.getValue("licenser"));
    keys.removeEmptyStrings();
    keys.addIfNotAlreadyThere(normaliseBundle(key));
    shared.setValue("licenser",keys.joinIntoString("\n"));
    return shared.saveIfNeeded();
}
} // namespace betong::bundle
#endif

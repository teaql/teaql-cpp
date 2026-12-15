#include <teaql/object_reference/codec.hpp>
#include <teaql/runtime/context.hpp>
#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <bit>
#include <climits>
#include <cstdlib>
#include <memory>

namespace teaql::object_reference {
namespace {
using Failure = ObjectReferenceFailure;
using Byte = unsigned char;
constexpr char domain[] = "teaql.secure-doc-ref.tsr1";
constexpr int nonce_size = 12, plain_size = 16, tag_size = 16;
using Packet = std::array<Byte, nonce_size + plain_size + tag_size>;

void require(bool condition, Failure reason) {
    if (!condition) {
        throw ObjectReferenceError(reason);
    }
}

bool valid_type(std::string_view text) {
    if (text.empty() || text.size() > INT_MAX || text.starts_with("\xef\xbb\xbf")) {
        return false;
    }
    for (std::size_t i = 0; i < text.size();) {
        const auto first = static_cast<Byte>(text[i++]);
        if (first < 128) {
            continue;
        }
        unsigned count;
        const auto read_lead_byte = [&]() -> bool {
            if (first >= 0xc2 && first <= 0xdf) {
                count = 1;
                return true;
            }
            if (first >= 0xe0 && first <= 0xef) {
                count = 2;
                return true;
            }
            if (first >= 0xf0 && first <= 0xf4) {
                count = 3;
                return true;
            }
            return false;
        };
        if (!read_lead_byte()) {
            return false;
        }
        if (text.size() - i < count) {
            return false;
        }
        const auto second = static_cast<Byte>(text[i]);
        if ((first == 0xe0 && second < 0xa0) || (first == 0xed && second >= 0xa0) ||
            (first == 0xf0 && second < 0x90) || (first == 0xf4 && second >= 0x90)) {
            return false;
        }
        while (count-- != 0) {
            if ((static_cast<Byte>(text[i++]) & 0xc0) != 0x80) {
                return false;
            }
        }
    }
    return true;
}

void pack(std::int64_t value, Byte* out) {
    auto bits = std::bit_cast<std::uint64_t>(value);
    for (int i = 7; i >= 0; --i) {
        out[i] = static_cast<Byte>(bits);
        bits >>= 8;
    }
}

std::int64_t unpack(const Byte* bytes) {
    std::uint64_t bits = 0;
    for (int i = 0; i < 8; ++i) {
        bits = (bits << 8) | bytes[i];
    }
    return std::bit_cast<std::int64_t>(bits);
}

template <std::size_t N>
std::array<Byte, 4 * ((N + 2) / 3) + 1> base64(const std::array<Byte, N>& data) {
    std::array<Byte, 4 * ((N + 2) / 3) + 1> out{};
    EVP_EncodeBlock(out.data(), data.data(), N);
    return out;
}

template <std::size_t N>
bool decode(std::string_view text, std::array<Byte, N>& out) {
    constexpr auto n = 4 * ((N + 2) / 3);
    if (text.size() != n) {
        return false;
    }
    std::array<Byte, 3 * n / 4> padded{};
    bool ok = EVP_DecodeBlock(padded.data(), reinterpret_cast<const Byte*>(text.data()), n) ==
              int(padded.size());
    if (ok) {
        std::copy_n(padded.begin(), N, out.begin());
        auto encoded = base64(out);
        ok = !CRYPTO_memcmp(text.data(), encoded.data(), n);
        OPENSSL_cleanse(encoded.data(), encoded.size());
    }
    OPENSSL_cleanse(padded.data(), padded.size());
    return ok;
}

using Cipher = std::unique_ptr<EVP_CIPHER_CTX, decltype(&EVP_CIPHER_CTX_free)>;

Cipher cipher(bool encrypt, const Byte* key, const Byte* nonce, std::string_view type) {
    const auto failure = encrypt ? Failure::ProtectFailed : Failure::Invalid;
    require(valid_type(type), failure);
    Cipher ctx(EVP_CIPHER_CTX_new(), EVP_CIPHER_CTX_free);
    int count = 0;
    require(
        ctx && EVP_CipherInit_ex(ctx.get(), EVP_aes_256_gcm(), nullptr, key, nonce, encrypt) == 1 &&
            EVP_CipherUpdate(ctx.get(),
                             nullptr,
                             &count,
                             reinterpret_cast<const Byte*>(domain),
                             sizeof(domain)) == 1 &&
            EVP_CipherUpdate(ctx.get(),
                             nullptr,
                             &count,
                             reinterpret_cast<const Byte*>(type.data()),
                             static_cast<int>(type.size())) == 1,
        failure);
    return ctx;
}
}

AesGcmCodec::AesGcmCodec() {
    const char* text = std::getenv("TEAQL_SECURE_DOC_REF_KEY");
    if (!text || !decode(text, key_)) {
        OPENSSL_cleanse(key_.data(), key_.size());
        throw ObjectReferenceError(Failure::Configuration);
    }
}

AesGcmCodec::~AesGcmCodec() {
    OPENSSL_cleanse(key_.data(), key_.size());
}

String AesGcmCodec::protect(const UserContext& user_context,
                            std::string_view type,
                            const ObjectReferenceIdentity& identity) const {
    Packet packet{};
    require(RAND_bytes(packet.data(), nonce_size) == 1, Failure::ProtectFailed);
    auto ctx = cipher(true, key_.data(), packet.data(), type);
    std::array<Byte, plain_size> plain;
    pack(identity.id(), plain.data());
    pack(identity.version(), plain.data() + 8);
    int written = 0, final = 0;
    const bool encrypted =
        EVP_EncryptUpdate(
            ctx.get(), packet.data() + nonce_size, &written, plain.data(), plain_size) == 1 &&
        written == plain_size &&
        EVP_EncryptFinal_ex(ctx.get(), packet.data() + nonce_size + written, &final) == 1 &&
        final == 0 &&
        EVP_CIPHER_CTX_ctrl(
            ctx.get(), EVP_CTRL_GCM_GET_TAG, tag_size, packet.data() + nonce_size + plain_size) ==
            1;
    OPENSSL_cleanse(plain.data(), plain.size());
    require(encrypted, Failure::ProtectFailed);
    auto encoded = base64(packet);
    String result("tsr1.", user_context.memory_resource());
    for (Byte c : encoded) {
        if (c == '=') {
            break;
        }
        result.push_back(c == '+' ? '-' : c == '/' ? '_' : static_cast<char>(c));
    }
    return result;
}

const ObjectReferenceIdentity& AesGcmCodec::restore(const UserContext& user_context,
                                                    std::string_view token,
                                                    std::string_view type) const {
    require(token.size() == 64 && token.starts_with("tsr1."), Failure::Invalid);
    std::array<char, 60> encoded;
    for (std::size_t i = 0; i < 59; ++i) {
        auto c = token[i + 5];
        require(c != '+' && c != '/' && c != '=', Failure::Invalid);
        encoded[i] = c == '-' ? '+' : c == '_' ? '/' : c;
    }
    encoded.back() = '=';
    Packet packet{};
    require(decode(std::string_view(encoded.data(), encoded.size()), packet), Failure::Invalid);
    auto ctx = cipher(false, key_.data(), packet.data(), type);
    std::array<Byte, plain_size + EVP_MAX_BLOCK_LENGTH> plain;
    int written = 0, final = 0;
    const bool verified =
        EVP_DecryptUpdate(
            ctx.get(), plain.data(), &written, packet.data() + nonce_size, plain_size) == 1 &&
        written == plain_size &&
        EVP_CIPHER_CTX_ctrl(
            ctx.get(), EVP_CTRL_GCM_SET_TAG, tag_size, packet.data() + nonce_size + plain_size) ==
            1 &&
        EVP_DecryptFinal_ex(ctx.get(), plain.data() + written, &final) == 1 && final == 0;
    if (!verified) {
        OPENSSL_cleanse(plain.data(), plain.size());
        throw ObjectReferenceError(Failure::Invalid);
    }
    auto id = unpack(plain.data()), version = unpack(plain.data() + 8);
    OPENSSL_cleanse(plain.data(), plain.size());
    return user_context.make_resource<Identity>(id, version);
}
}

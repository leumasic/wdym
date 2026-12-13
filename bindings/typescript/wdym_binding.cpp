#include <emscripten/bind.h>
#include <emscripten/val.h>

#include <array>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <format>
#include <limits>
#include <map>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

import wdym;

template <typename Struct, typename Member>
struct BoundField {
  using MemberType = Member;

  const char* name;
  Member Struct::* member;
  bool isRequired;
};

template <typename Struct>
struct BoundStruct;

template <typename Enum>
struct BoundEnum;

template <typename Tokenizer>
struct BoundTokenizer;

#include "bound_types.h"

using emscripten::val;

template <typename T, template <typename...> typename Template>
constexpr bool IS_TEMPLATE_SPECIALIZATION_OF = false;
template <template <typename...> typename Template, typename... Arguments>
constexpr bool IS_TEMPLATE_SPECIALIZATION_OF<Template<Arguments...>, Template> = true;

[[noreturn]] void throwJsError(const char* errorType, const std::string& message) {
  val::global(errorType).new_(message).throw_();
}

val writeExceptionToJs(const std::exception& exception) {
  return val::global("Error").new_(std::string(exception.what()));
}

template <auto function>
struct JsErrorConverter;

template <typename Result, typename... Arguments, Result (*function)(Arguments...)>
struct JsErrorConverter<function> {
  static Result call(Arguments... arguments) {
    std::optional<val> error;
    try {
      return function(std::forward<Arguments>(arguments)...);
    } catch (const std::exception& exception) {
      error = writeExceptionToJs(exception);
    }

    error->throw_();
  }
};

bool isJsObject(const val& value) {
  return !value.isNull() && value.typeOf().as<std::string>() == "object";
}

template <typename T>
T readFromJs(const val& value, const std::string& name);

template <typename T>
T readStructFromJs(const val& value, const std::string& name) {
  if (!isJsObject(value))
    throwJsError("TypeError", name + " must be an object");

  T result{};

  template for (constexpr auto boundField : BoundStruct<T>::FIELDS) {
    const std::string fieldName = name + "." + boundField.name;
    const val fieldValue = value[boundField.name];

    if (!fieldValue.isUndefined())
      result.*boundField.member =
          readFromJs<typename decltype(boundField)::MemberType>(fieldValue, fieldName);
    else if (boundField.isRequired)
      throwJsError("TypeError", fieldName + " is required");
  }

  return result;
}

template <typename... Alternatives>
std::variant<Alternatives...> readVariantFromJs(
    const val& value,
    const std::string& name,
    std::type_identity<std::variant<Alternatives...>>
) {
  template for (constexpr auto alternative : {std::type_identity<Alternatives>{}...}) {
    using Alternative = typename decltype(alternative)::type;

    if constexpr (std::same_as<Alternative, std::string>) {
      if (value.isString())
        return readFromJs<Alternative>(value, name);
    } else {
      if (isJsObject(value) && value["type"].strictlyEquals(val(BoundStruct<Alternative>::NAME)))
        return readStructFromJs<Alternative>(value, name);
    }
  }

  throwJsError("TypeError", name + " does not match any of its allowed types");
}

template <typename T>
T readFromJs(const val& value, const std::string& name) {
  if constexpr (std::same_as<T, bool>) {
    if (!value.isTrue() && !value.isFalse())
      throwJsError("TypeError", name + " must be a boolean");

    return value.isTrue();
  } else if constexpr (std::same_as<T, char32_t>) {
    return readFromJs<std::uint32_t>(value, name);
  } else if constexpr (std::integral<T>) {
    if (!value.isNumber())
      throwJsError("TypeError", name + " must be a number");

    const double number = value.as<double>();
    if (std::trunc(number) != number ||
        number < std::numeric_limits<T>::min() ||
        number > std::numeric_limits<T>::max())
      throwJsError(
          "RangeError",
          std::format(
              "{} must be an integer from {} to {}",
              name,
              std::numeric_limits<T>::min(),
              std::numeric_limits<T>::max()
          )
      );

    return static_cast<T>(number);
  } else if constexpr (std::same_as<T, std::string>) {
    if (!value.isString())
      throwJsError("TypeError", name + " must be a string");

    return value.as<std::string>();
  } else if constexpr (std::is_enum_v<T>) {
    if (value.isString()) {
      const std::string givenName = value.as<std::string>();

      for (const auto& [enumeratorName, enumerator] : BoundEnum<T>::ENUMERATORS)
        if (givenName == enumeratorName)
          return enumerator;
    }

    throwJsError(
        "TypeError",
        std::format("{} must be one of {}", name, BoundEnum<T>::ENUMERATORS | std::views::keys)
    );
  } else if constexpr (IS_TEMPLATE_SPECIALIZATION_OF<T, std::vector>) {
    if (!value.isArray())
      throwJsError("TypeError", name + " must be an array");

    T values;
    for (std::uint32_t index = 0; index < value["length"].as<std::uint32_t>(); ++index)
      values.push_back(
          readFromJs<typename T::value_type>(value[index], std::format("{}[{}]", name, index))
      );

    return values;
  } else if constexpr (IS_TEMPLATE_SPECIALIZATION_OF<T, std::map>) {
    if (!isJsObject(value) || value.isArray())
      throwJsError("TypeError", name + " must be an object");

    const val keys = val::global("Object").call<val>("keys", value);
    T values;
    for (std::uint32_t index = 0; index < keys["length"].as<std::uint32_t>(); ++index) {
      const auto key = readFromJs<typename T::key_type>(keys[index], name + " key");
      values.emplace(
          key, readFromJs<typename T::mapped_type>(value[key], std::format("{}[{:?}]", name, key))
      );
    }

    return values;
  } else if constexpr (IS_TEMPLATE_SPECIALIZATION_OF<T, std::variant>) {
    return readVariantFromJs(value, name, std::type_identity<T>{});
  } else {
    return readStructFromJs<T>(value, name);
  }
}

template <typename T>
T readFromJsOrDefault(const std::optional<val>& value, const std::string& name) {
  return value && !value->isUndefined() ? readFromJs<T>(*value, name) : T{};
}

std::vector<std::string> readStringsFromJs(const val& iterable, const std::string& name) {
  if (!isJsObject(iterable) ||
      !iterable[val::global("Symbol")["iterator"]].instanceof(val::global("Function")))
    throwJsError("TypeError", name + " must be iterable");

  return readFromJs<std::vector<std::string>>(
      val::global("Array").call<val>("from", iterable), name
  );
}

std::vector<std::byte> readBytesFromJs(const val& value, const std::string& name) {
  if (!value.instanceof(val::global("Uint8Array")))
    throwJsError("TypeError", name + " must be a Uint8Array");

  std::vector<std::byte> bytes(value["length"].as<std::size_t>());
  val(emscripten::typed_memory_view(bytes.size(), reinterpret_cast<std::uint8_t*>(bytes.data())))
      .call<void>("set", value);
  return bytes;
}

std::vector<std::uint32_t> readTokenIdsFromJs(const val& value, const std::string& name) {
  if (value.instanceof(val::global("Uint32Array")))
    return emscripten::convertJSArrayToNumberVector<std::uint32_t>(value);

  return readFromJs<std::vector<std::uint32_t>>(value, name);
}

val writeBytesToJs(std::span<const std::byte> bytes) {
  return val::global("Uint8Array")
      .new_(
          emscripten::typed_memory_view(
              bytes.size(), reinterpret_cast<const std::uint8_t*>(bytes.data())
          )
      );
}

val writeTokenIdsToJs(std::span<const std::uint32_t> tokenIds) {
  return val::global("Uint32Array")
      .new_(emscripten::typed_memory_view(tokenIds.size(), tokenIds.data()));
}

template <typename T>
val writeToJs(const T& value);

template <typename T>
val writeStructToJs(const T& value) {
  val object = val::object();

  template for (constexpr auto boundField : BoundStruct<T>::FIELDS) {
    object.set(boundField.name, writeToJs(value.*boundField.member));
  }

  return object;
}

template <typename T>
val writeToJs(const T& value) {
  if constexpr (std::same_as<T, bool> || std::same_as<T, std::string>) {
    return val(value);
  } else if constexpr (std::integral<T>) {
    return val(static_cast<double>(value));
  } else if constexpr (IS_TEMPLATE_SPECIALIZATION_OF<T, std::vector>) {
    val array = val::array();
    for (std::uint32_t index = 0; index < value.size(); ++index)
      array.set(index, writeToJs(value[index]));
    return array;
  } else if constexpr (IS_TEMPLATE_SPECIALIZATION_OF<T, std::map>) {
    val object = val::object();
    for (const auto& [key, mappedValue] : value)
      object.set(key, writeToJs(mappedValue));
    return object;
  } else {
    return writeStructToJs(value);
  }
}

val writePartsToJs(std::span<const wdym::TextOrMarkupToken> parts) {
  val array = val::array();

  for (std::uint32_t index = 0; index < parts.size(); ++index) {
    if (const auto* text = std::get_if<std::string>(&parts[index])) {
      array.set(index, *text);
    } else {
      val markupTokenObject = writeStructToJs(std::get<wdym::MarkupToken>(parts[index]));
      markupTokenObject.set("type", BoundStruct<wdym::MarkupToken>::NAME);
      array.set(index, markupTokenObject);
    }
  }

  return array;
}

val writeToJs(const std::optional<std::uint32_t>& tokenId) {
  return tokenId ? val(*tokenId) : val::undefined();
}

template <wdym::Tokenizer T>
struct JsTokenizer {
  using TrainOptions = T::TrainOptions;
  using Settings = T::Settings;
  using EncodeOptions = T::EncodeOptions;
  using DecodeOptions = T::DecodeOptions;

  static val train(const val& options) {
    const auto trainOptions = readStructFromJs<TrainOptions>(options, "options");
    const auto settings = readFromJsOrDefault<Settings>(options["settings"], "options.settings");
    const auto normalization = readFromJsOrDefault<wdym::NormalizationSettings>(
        options["normalization"], "options.normalization"
    );
    const auto texts = readStringsFromJs(options["sentenceIterator"], "options.sentenceIterator");

    const val promise = val::global("Promise");
    try {
      return promise.call<val>(
          "resolve", val(T::train(texts, trainOptions, settings, normalization))
      );
    } catch (const std::exception& exception) {
      return promise.call<val>("reject", writeExceptionToJs(exception));
    }
  }

  static T fromBytes(const val& bytes) { return T::fromBytes(readBytesFromJs(bytes, "bytes")); }

  static T fromSentencePiece(const val& bytes, std::optional<val> options) {
    const auto importOptions =
        readFromJsOrDefault<wdym::SentencePieceImportOptions>(options, "options");
    return T::fromSentencePiece(readBytesFromJs(bytes, "bytes"), importOptions);
  }

  static T fromHuggingFace(const val& bytes) {
    return T::fromHuggingFace(readBytesFromJs(bytes, "bytes"));
  }

  static val toBytes(const T& tokenizer) { return writeBytesToJs(tokenizer.toBytes()); }

  static std::string normalize(const T& tokenizer, const val& text) {
    return tokenizer.normalize(readFromJs<std::string>(text, "text"));
  }

  static val encode(const T& tokenizer, const val& text, std::optional<val> options) {
    const auto encodeOptions = readFromJsOrDefault<EncodeOptions>(options, "options");
    return writeTokenIdsToJs(
        tokenizer.encode(readFromJs<std::string>(text, "text"), encodeOptions)
    );
  }

  static val encodeParts(const T& tokenizer, const val& parts, std::optional<val> options) {
    const auto encodeOptions = readFromJsOrDefault<EncodeOptions>(options, "options");
    return writeTokenIdsToJs(tokenizer.encodeParts(
        readFromJs<std::vector<wdym::TextOrMarkupToken>>(parts, "parts"), encodeOptions
    ));
  }

  static std::string decode(const T& tokenizer, const val& tokenIds, std::optional<val> options) {
    const auto decodeOptions = readFromJsOrDefault<DecodeOptions>(options, "options");
    return tokenizer.decode(readTokenIdsFromJs(tokenIds, "tokenIds"), decodeOptions);
  }

  static val decodeParts(const T& tokenizer, const val& tokenIds, std::optional<val> options) {
    const auto decodeOptions = readFromJsOrDefault<DecodeOptions>(options, "options");
    return writePartsToJs(
        tokenizer.decodeParts(readTokenIdsFromJs(tokenIds, "tokenIds"), decodeOptions)
    );
  }

  static val tokenToId(const T& tokenizer, const val& token) {
    if (token.isString())
      return writeToJs(tokenizer.tokenToId(token.as<std::string>()));

    const std::vector<std::byte> tokenBytes = readBytesFromJs(token, "token");
    return writeToJs(tokenizer.tokenToId(
        std::string_view(reinterpret_cast<const char*>(tokenBytes.data()), tokenBytes.size())
    ));
  }

  static val markupTokenToId(const T& tokenizer, const val& token) {
    return writeToJs(tokenizer.markupTokenToId(readFromJs<std::string>(token, "token")));
  }

  static val idToToken(const T& tokenizer, const val& tokenId) {
    const std::optional<std::string_view> token =
        tokenizer.idToToken(readFromJs<std::uint32_t>(tokenId, "tokenId"));
    return token ? writeBytesToJs(std::as_bytes(std::span(*token))) : val::undefined();
  }
};

template <wdym::Tokenizer T>
void bindTokenizer() {
  using Methods = JsTokenizer<T>;

  emscripten::class_<T>(BoundTokenizer<T>::NAME)
      .class_function("train", &JsErrorConverter<&Methods::train>::call)
      .class_function("fromBytes", &JsErrorConverter<&Methods::fromBytes>::call)
      .class_function("fromSentencePiece", &JsErrorConverter<&Methods::fromSentencePiece>::call)
      .class_function("fromHuggingFace", &JsErrorConverter<&Methods::fromHuggingFace>::call)
      .function("toBytes", &JsErrorConverter<&Methods::toBytes>::call)
      .function("normalize", &JsErrorConverter<&Methods::normalize>::call)
      .function("encode", &JsErrorConverter<&Methods::encode>::call)
      .function("encodeParts", &JsErrorConverter<&Methods::encodeParts>::call)
      .function("decode", &JsErrorConverter<&Methods::decode>::call)
      .function("decodeParts", &JsErrorConverter<&Methods::decodeParts>::call)
      .function("tokenToId", &JsErrorConverter<&Methods::tokenToId>::call)
      .function("markupTokenToId", &JsErrorConverter<&Methods::markupTokenToId>::call)
      .function("idToToken", &JsErrorConverter<&Methods::idToToken>::call);
}

template <wdym::NormalizationStep (*getStep)()>
val getJsNormalizationStep() {
  return writeToJs(getStep());
}

EMSCRIPTEN_BINDINGS(wdym) {
  emscripten::register_optional<val>();

  bindTokenizer<wdym::BytePairEncoding>();

  using wdym::NormalizationStep;
  emscripten::class_<NormalizationStep>("NormalizationStep")
      .class_function("getNfd", &getJsNormalizationStep<&NormalizationStep::getNfd>)
      .class_function("getNfc", &getJsNormalizationStep<&NormalizationStep::getNfc>)
      .class_function("getNfkd", &getJsNormalizationStep<&NormalizationStep::getNfkd>)
      .class_function("getNfkc", &getJsNormalizationStep<&NormalizationStep::getNfkc>)
      .class_function("getLowercase", &getJsNormalizationStep<&NormalizationStep::getLowercase>)
      .class_function(
          "getNonspacingMarkRemoval",
          &getJsNormalizationStep<&NormalizationStep::getNonspacingMarkRemoval>
      );
}

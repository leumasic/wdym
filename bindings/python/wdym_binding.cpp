#include <nanobind/nanobind.h>
#include <nanobind/operators.h>
#include <nanobind/stl/filesystem.h>
#include <nanobind/stl/map.h>
#include <nanobind/stl/optional.h>
#include <nanobind/stl/string.h>
#include <nanobind/stl/string_view.h>
#include <nanobind/stl/variant.h>
#include <nanobind/stl/vector.h>

import std;
import wdym;
import binding_reflection;

namespace nb = nanobind;
using namespace nb::literals;
namespace fs = std::filesystem;

namespace nanobind::detail {
template <>
struct type_caster<char32_t> {
  NB_TYPE_CASTER(char32_t, const_name("int"))

  bool from_python(handle source, std::uint32_t flags, cleanup_list* cleanup) noexcept {
    make_caster<std::uint32_t> uint32Caster;
    if (!uint32Caster.from_python(source, flags, cleanup))
      return false;

    value = uint32Caster.value;
    return true;
  }

  static handle from_cpp(char32_t codePoint, rv_policy policy, cleanup_list* cleanup) noexcept {
    return make_caster<std::uint32_t>::from_cpp(codePoint, policy, cleanup);
  }
};
}  // namespace nanobind::detail

// The lengths we go to to make our python friends happy...
consteval std::string toSnakeCase(std::string_view name) {
  std::string snakeCaseName;

  for (const char character : name) {
    if (character >= 'A' && character <= 'Z') {
      snakeCaseName.push_back('_');
      snakeCaseName.push_back(static_cast<char>(character - 'A' + 'a'));
    } else {
      snakeCaseName.push_back(character);
    }
  }

  return snakeCaseName;
}

consteval std::string toUpperSnakeCase(std::string_view name) {
  std::string upperSnakeCaseName;

  for (const char character : name) {
    if (character >= 'A' && character <= 'Z' && !upperSnakeCaseName.empty())
      upperSnakeCaseName.push_back('_');

    upperSnakeCaseName.push_back(
        character >= 'a' && character <= 'z' ? static_cast<char>(character - 'a' + 'A') : character
    );
  }

  return upperSnakeCaseName;
}

consteval const char* getPythonEnumeratorName(std::meta::info enumerator) {
  return std::define_static_string(toUpperSnakeCase(std::meta::identifier_of(enumerator)));
}

consteval const char* getPythonFieldName(std::meta::info field) {
  return std::define_static_string(toSnakeCase(std::meta::identifier_of(field)));
}

template <typename T, std::size_t FieldIndex>
using FieldType = [:std::meta::type_of(getFields(^^T)[FieldIndex]):];

template <std::meta::info Field, typename T>
auto makeFieldArgument(const T& defaults) {
  constexpr auto PYTHON_FIELD_NAME = getPythonFieldName(Field);

  if constexpr (std::meta::has_default_member_initializer(Field))
    return nb::arg(PYTHON_FIELD_NAME) = defaults.[:Field:];
  else
    return nb::arg(PYTHON_FIELD_NAME);
}

template <typename T>
nb::class_<T> bindStruct(nb::module_& m) {
  static constexpr auto FIELDS = getFields(^^T);
  const T defaults{};

  nb::class_<T> cls(m, getIdentifier(^^T));
  if constexpr (FIELDS.empty())
    cls.def(nb::init<>());
  else
    [&]<std::size_t... FieldIndices>(std::index_sequence<FieldIndices...>) {
      cls.def(
          nb::init<FieldType<T, FieldIndices>...>(),
          nb::kw_only(),
          makeFieldArgument<FIELDS[FieldIndices]>(defaults)...
      );
    }(std::make_index_sequence<FIELDS.size()>());

  template for (constexpr auto field : FIELDS) {
    const auto setterArgument = nb::arg("value");
    cls.def_rw(getPythonFieldName(field), &[:field:], nb::for_setter(setterArgument));
  }

  cls.def(nb::self == nb::self);
  return cls;
}

template <typename T>
void bindEnum(nb::module_& m) {
  nb::enum_<T> enumeration(m, getIdentifier(^^T));

  template for (constexpr auto enumerator : getEnumerators(^^T))
    enumeration.value(getPythonEnumeratorName(enumerator), [:enumerator:]);
}

class GilSafeObject {
 public:
  ~GilSafeObject() {
    nb::gil_scoped_acquire acquire;
    object.reset();
  }

  nb::object object;
};

wdym::TextStream streamPythonTexts(nb::handle iterator) {
  GilSafeObject current;

  while (true) {
    std::string_view text;

    {
      nb::gil_scoped_acquire acquire;
      current.object = nb::steal(PyIter_Next(iterator.ptr()));

      if (!current.object.is_valid()) {
        if (PyErr_Occurred())
          throw nb::python_error();

        co_return;
      }

      // TODO: parametrize hardcoded "sentence_iterator"
      if (!nb::isinstance<nb::str>(current.object))
        throw nb::type_error("sentence_iterator must yield str");

      text = nb::cast<std::string_view>(current.object);
    }

    co_yield text;
  }
}

template <wdym::Tokenizer T>
void bindTrain(nb::class_<T>& cls) {
  using TrainOptions = T::TrainOptions;
  using Settings = T::Settings;
  static constexpr auto TRAIN_OPTION_FIELDS = getFields(^^TrainOptions);
  const TrainOptions defaultTrainOptions{};

  const auto settingsArgument = nb::arg("settings") = Settings{};
  const auto normalizationArgument = nb::arg("normalization") = wdym::NormalizationSettings{};

  [&]<std::size_t... FieldIndices>(std::index_sequence<FieldIndices...>) {
    cls.def_static(
           "train",
           [](const fs::path& input,
              FieldType<TrainOptions, FieldIndices>... trainOptionValues,
              Settings settings,
              wdym::NormalizationSettings normalization) {
             const TrainOptions trainOptions{trainOptionValues...};

             nb::gil_scoped_release release;

             return T::trainFromFiles(input, trainOptions, settings, normalization);
           },
           nb::kw_only(),
           "input"_a,
           makeFieldArgument<TRAIN_OPTION_FIELDS[FieldIndices]>(defaultTrainOptions)...,
           settingsArgument,
           normalizationArgument
    )
        .def_static(
            "train",
            [](const std::vector<fs::path>& input,
               FieldType<TrainOptions, FieldIndices>... trainOptionValues,
               Settings settings,
               wdym::NormalizationSettings normalization) {
              const TrainOptions trainOptions{trainOptionValues...};

              nb::gil_scoped_release release;

              return T::trainFromFiles(input, trainOptions, settings, normalization);
            },
            nb::kw_only(),
            "input"_a,
            makeFieldArgument<TRAIN_OPTION_FIELDS[FieldIndices]>(defaultTrainOptions)...,
            settingsArgument,
            normalizationArgument
        )
        .def_static(
            "train",
            [](const fs::path& inputLines,
               FieldType<TrainOptions, FieldIndices>... trainOptionValues,
               Settings settings,
               wdym::NormalizationSettings normalization) {
              const TrainOptions trainOptions{trainOptionValues...};

              nb::gil_scoped_release release;

              return T::trainFromFileLines(inputLines, trainOptions, settings, normalization);
            },
            nb::kw_only(),
            "input_lines"_a,
            makeFieldArgument<TRAIN_OPTION_FIELDS[FieldIndices]>(defaultTrainOptions)...,
            settingsArgument,
            normalizationArgument
        )
        .def_static(
            "train",
            [](const std::vector<fs::path>& inputLines,
               FieldType<TrainOptions, FieldIndices>... trainOptionValues,
               Settings settings,
               wdym::NormalizationSettings normalization) {
              const TrainOptions trainOptions{trainOptionValues...};

              nb::gil_scoped_release release;

              return T::trainFromFileLines(inputLines, trainOptions, settings, normalization);
            },
            nb::kw_only(),
            "input_lines"_a,
            makeFieldArgument<TRAIN_OPTION_FIELDS[FieldIndices]>(defaultTrainOptions)...,
            settingsArgument,
            normalizationArgument
        )
        .def_static(
            "train",
            [](nb::typed<nb::iterable, nb::str> sentenceIterator,
               FieldType<TrainOptions, FieldIndices>... trainOptionValues,
               Settings settings,
               wdym::NormalizationSettings normalization) {
              const TrainOptions trainOptions{trainOptionValues...};
              const nb::object iterator = nb::iter(sentenceIterator);

              nb::gil_scoped_release release;

              return T::train(streamPythonTexts(iterator), trainOptions, settings, normalization);
            },
            nb::kw_only(),
            "sentence_iterator"_a,
            makeFieldArgument<TRAIN_OPTION_FIELDS[FieldIndices]>(defaultTrainOptions)...,
            settingsArgument,
            normalizationArgument
        );
  }(std::make_index_sequence<TRAIN_OPTION_FIELDS.size()>());
}

template <wdym::Tokenizer T>
void bindTokenizer(nb::module_& m) {
  using EncodeOptions = T::EncodeOptions;
  using DecodeOptions = T::DecodeOptions;

  nb::class_<T> cls(m, getIdentifier(^^T));
  bindTrain(cls);

  cls.def_static("load", &T::load, "path"_a)
      .def("save", &T::save, "path"_a)
      .def_static(
          "from_bytes",
          [](const nb::bytes& data) {
            return T::fromBytes(std::span(static_cast<const std::byte*>(data.data()), data.size()));
          },
          "data"_a
      )
      .def_static(
          "load_sentencepiece",
          &T::loadSentencePiece,
          "path"_a,
          nb::arg("options") = wdym::SentencePieceImportOptions{}
      )
      .def_static(
          "from_sentencepiece",
          [](const nb::bytes& data, const wdym::SentencePieceImportOptions& options) {
            return T::fromSentencePiece(
                std::span(static_cast<const std::byte*>(data.data()), data.size()), options
            );
          },
          "data"_a,
          nb::arg("options") = wdym::SentencePieceImportOptions{}
      )
      .def_static("load_hugging_face", &T::loadHuggingFace, "path"_a)
      .def_static(
          "from_hugging_face",
          [](const nb::bytes& data) {
            return T::fromHuggingFace(
                std::span(static_cast<const std::byte*>(data.data()), data.size())
            );
          },
          "data"_a
      )
      .def(
          "to_bytes",
          [](const T& tokenizer) {
            const std::vector<std::byte> bytes = tokenizer.toBytes();
            return nb::bytes(bytes.data(), bytes.size());
          }
      )
      .def("normalize", &T::normalize, "text"_a)
      .def(
          "encode",
          [](const T& tokenizer, std::string_view text, EncodeOptions options) {
            nb::gil_scoped_release release;
            return tokenizer.encode(text, options);
          },
          "text"_a,
          nb::arg("options") = EncodeOptions{}
      )
      .def(
          "encode_parts",
          [](const T& tokenizer,
             const std::vector<wdym::TextOrMarkupToken>& parts,
             EncodeOptions options) {
            nb::gil_scoped_release release;
            return tokenizer.encodeParts(parts, options);
          },
          "parts"_a,
          nb::arg("options") = EncodeOptions{}
      )
      .def(
          "decode",
          [](const T& tokenizer,
             const std::vector<std::uint32_t>& tokenIds,
             DecodeOptions options) {
            nb::gil_scoped_release release;
            return tokenizer.decode(tokenIds, options);
          },
          "token_ids"_a,
          nb::arg("options") = DecodeOptions{}
      )
      .def(
          "decode_parts",
          [](const T& tokenizer,
             const std::vector<std::uint32_t>& tokenIds,
             DecodeOptions options) {
            nb::gil_scoped_release release;
            return tokenizer.decodeParts(tokenIds, options);
          },
          "token_ids"_a,
          nb::arg("options") = DecodeOptions{}
      )
      .def(
          "token_to_id",
          [](const T& tokenizer, std::string_view token) { return tokenizer.tokenToId(token); },
          "token"_a
      )
      .def(
          "token_to_id",
          [](const T& tokenizer, const nb::bytes& token) {
            return tokenizer.tokenToId(std::string_view(token.c_str(), token.size()));
          },
          "token"_a
      )
      .def(
          "markup_token_to_id",
          [](const T& tokenizer, std::string_view token) {
            return tokenizer.markupTokenToId(token);
          },
          "token"_a
      )
      .def(
          "id_to_token",
          [](const T& tokenizer, std::uint32_t tokenId) {
            return tokenizer.idToToken(tokenId).transform([](std::string_view token) {
              return nb::bytes(token.data(), token.size());
            });
          },
          "token_id"_a
      );
}

NB_MODULE(wdym_ext, m) {
  // See https://docs.python.org/3.15/c-api/exceptions.html for Python C exception APIs
  nb::register_exception_translator([](const std::exception_ptr& exception, void*) {
    try {
      std::rethrow_exception(exception);
    } catch (const std::filesystem::filesystem_error& error) {
      nb::object osError = nb::handle(PyExc_OSError)(
          error.code().value(), error.code().message(), error.path1().string()
      );
      PyErr_SetRaisedException(osError.release().ptr());
    }
  });

  bindStruct<wdym::ReplacementRule>(m);
  bindStruct<wdym::NormalizationStep>(m)
      .def_static("get_nfd", &wdym::NormalizationStep::getNfd)
      .def_static("get_nfc", &wdym::NormalizationStep::getNfc)
      .def_static("get_nfkd", &wdym::NormalizationStep::getNfkd)
      .def_static("get_nfkc", &wdym::NormalizationStep::getNfkc)
      .def_static("get_lowercase", &wdym::NormalizationStep::getLowercase)
      .def_static(
          "get_nonspacing_mark_removal", &wdym::NormalizationStep::getNonspacingMarkRemoval
      );
  bindStruct<wdym::KeepInvalidUtf8>(m);
  bindEnum<wdym::InvalidUtf8ReplacementUnit>(m);
  bindStruct<wdym::NormalizationSettings>(m);
  bindStruct<wdym::MarkupToken>(m);
  bindStruct<wdym::ByteFallback>(m);
  bindStruct<wdym::DropCharacter>(m);
  bindEnum<wdym::WordDelimiterPlacement>(m);
  bindStruct<wdym::DelimiterSplitting>(m);
  bindStruct<wdym::PatternSplitting>(m);
  bindStruct<wdym::NoSplitting>(m);
  bindEnum<wdym::SymbolUnit>(m);
  bindStruct<wdym::BytePairEncodingSettings>(m);
  bindStruct<wdym::CodePointRange>(m);
  bindEnum<wdym::CharacterMerging>(m);
  bindStruct<wdym::CharacterClass>(m);
  bindStruct<wdym::BytePairEncodingEncodeOptions>(m);
  bindStruct<wdym::BytePairEncodingDecodeOptions>(m);
  bindStruct<wdym::SentencePieceImportOptions>(m);

  bindTokenizer<wdym::BytePairEncoding>(m);
}

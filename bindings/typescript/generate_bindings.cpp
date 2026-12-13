// Clang, which is used by embind, doesn't support C++ 26 reflection yet. Hence, this file is
// compiled with clang to generate reflected members for embind to use.
// TODO: have wdym_binding.cpp subsume this file when possible
import std;
import wdym;
import binding_reflection;

template <typename T>
constexpr bool IS_INTERFACE = std::is_class_v<T> &&
                              !std::same_as<T, std::string> &&
                              !isTemplateSpecializationOf(^^T, ^^std::vector) &&
                              !isTemplateSpecializationOf(^^T, ^^std::map) &&
                              !isTemplateSpecializationOf(^^T, ^^std::variant);

class BindingGenerator {
 public:
  template <wdym::Tokenizer T>
  void addTokenizer() {
    addInterface<typename T::TrainOptions>();
    addInterface<typename T::Settings>();
    addInterface<wdym::NormalizationSettings>();
    addInterface<typename T::EncodeOptions>();
    addInterface<typename T::DecodeOptions>();
    addInterface<wdym::SentencePieceImportOptions>();

    boundDefinitions_ += std::format(
        R"(template <>
struct BoundTokenizer<wdym::{0}> {{
  static constexpr const char* NAME = "{0}";
}};

)",
        getIdentifier(^^T)
    );
  }

  std::string getInterfaceDeclarations() const {
    std::string interfaceDeclarations;

    for (const auto& [name, fieldDeclarations] : interfaceNameToFieldDeclarations_)
      interfaceDeclarations += std::format(
          "export interface {} {{\n{}{}}}\n\n",
          name,
          taggedInterfaceNames_.contains(name) ? std::format("  type: \"{}\";\n", name) : "",
          fieldDeclarations
      );

    return interfaceDeclarations;
  }

  const std::string& getBoundDefinitions() const { return boundDefinitions_; }

 private:
  template <typename T>
  std::string getType() {
    if constexpr (std::same_as<T, bool>)
      return "boolean";
    else if constexpr (std::integral<T>)
      return "number";
    else if constexpr (std::same_as<T, std::string>)
      return "string";
    else if constexpr (std::is_enum_v<T>)
      return getEnumType<T>();
    else if constexpr (isTemplateSpecializationOf(^^T, ^^std::vector))
      return isTemplateSpecializationOf(^^typename T::value_type, ^^std::variant)
                 ? std::format("({})[]", getType<typename T::value_type>())
                 : std::format("{}[]", getType<typename T::value_type>());
    else if constexpr (isTemplateSpecializationOf(^^T, ^^std::map))
      return std::format(
          "Record<{}, {}>", getType<typename T::key_type>(), getType<typename T::mapped_type>()
      );
    else if constexpr (isTemplateSpecializationOf(^^T, ^^std::variant))
      return getVariantType<T>();
    else {
      addInterface<T>();
      return getIdentifier(^^T);
    }
  }

  template <typename T>
  std::string getFieldDeclarations() {
    std::string fieldDeclarations;

    template for (constexpr auto field : getFields(^^T)) {
      fieldDeclarations += std::format(
          "  {}{}: {};\n",
          getIdentifier(field),
          std::meta::has_default_member_initializer(field) ? "?" : "",
          getType<typename[:std::meta::type_of(field):]>()
      );
    }

    return fieldDeclarations;
  }

  template <typename Variant>
  std::string getVariantType() {
    std::vector<std::string> alternativeTypes;

    template for (
        constexpr auto alternative :
        std::define_static_array(std::meta::template_arguments_of(^^Variant))
    ) {
      using Alternative = typename[:alternative:];

      if constexpr (IS_INTERFACE<Alternative>)
        taggedInterfaceNames_.insert(getIdentifier(alternative));
      alternativeTypes.push_back(getType<Alternative>());
    }

    return alternativeTypes |
           std::views::join_with(std::string_view(" | ")) |
           std::ranges::to<std::string>();
  }

  template <typename Enum>
  std::string getEnumType() {
    std::vector<std::string> enumeratorTypes;
    std::vector<std::string> boundEnumerators;

    template for (constexpr auto enumerator : getEnumerators(^^Enum)) {
      enumeratorTypes.push_back(std::format("\"{}\"", getIdentifier(enumerator)));
      boundEnumerators.push_back(
          std::format(
              R"(
      std::pair{{"{1}", wdym::{0}::{1}}})",
              getIdentifier(^^Enum),
              getIdentifier(enumerator)
          )
      );
    }

    if (boundEnumNames_.insert(getIdentifier(^^Enum)).second)
      boundDefinitions_ += std::format(
          R"(template <>
struct BoundEnum<wdym::{}> {{
  static constexpr std::array ENUMERATORS = {{{}}};
}};

)",
          getIdentifier(^^Enum),
          boundEnumerators | std::views::join_with(',') | std::ranges::to<std::string>()
      );

    return enumeratorTypes |
           std::views::join_with(std::string_view(" | ")) |
           std::ranges::to<std::string>();
  }

  template <typename T>
  void addInterface() {
    const std::string name = getIdentifier(^^T);

    if (interfaceNameToFieldDeclarations_.contains(name))
      return;

    interfaceNameToFieldDeclarations_[name] = getFieldDeclarations<T>();
    addBoundStruct<T>();
  }

  template <typename T>
  void addBoundStruct() {
    std::vector<std::string> boundFields;

    template for (constexpr auto field : getFields(^^T)) boundFields.push_back(
        std::format(
            R"(
      BoundField{{"{1}", &wdym::{0}::{1}, {2}}})",
            getIdentifier(^^T),
            getIdentifier(field),
            !std::meta::has_default_member_initializer(field)
        )
    );

    boundDefinitions_ += std::format(
        R"(template <>
struct BoundStruct<wdym::{0}> {{
  static constexpr const char* NAME = "{0}";
  static constexpr auto FIELDS = std::make_tuple({1});
}};

)",
        getIdentifier(^^T),
        boundFields | std::views::join_with(',') | std::ranges::to<std::string>()
    );
  }

  std::map<std::string, std::string> interfaceNameToFieldDeclarations_;
  std::set<std::string> taggedInterfaceNames_;
  std::set<std::string> boundEnumNames_;
  std::string boundDefinitions_;
};

int main(int argc, char** argv) {
  if (argc != 3) {
    std::println(std::cerr, "usage: {} <bound types header> <interfaces file>", argv[0]);
    return 1;
  }

  BindingGenerator generator;
  generator.addTokenizer<wdym::BytePairEncoding>();

  std::ofstream header(argv[1]);
  header << "#pragma once\n\n" << generator.getBoundDefinitions();

  std::ofstream interfaces(argv[2]);
  interfaces << generator.getInterfaceDeclarations();
}

namespace liminal::platform {
namespace {
constexpr FinalNotes delivery={liminal_final_attack,liminal_final_release,liminal_final_clear};
}
const FinalNotes& finalNotes() { return delivery; }
}

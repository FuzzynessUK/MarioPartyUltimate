// What each of Board Changes' options does (part of ultimate_ui.cpp), shown over its choices: mpu_option_catalog.cpp's.
const char* change_about(const std::atomic<int>* v) {
    const auto id = mpu_opts::id_of(v);
    const mpu_catalog::Entry* e = id ? mpu_catalog::find(*id) : nullptr;
    return e != nullptr ? e->about : "";
}

// Native replacement for the Common Dialog control (`comdlg32.ocx`, library
// MSComDlg; MP-0008, REQ-0002). Included once by forms.cpp after
// ocx_support.inc, inside namespace wfc::detail. Internal to the WFC evaluator; not part of the
// public API.

// ----- Common Dialog -------------------------------------------------------------

namespace {

// The user cancelled: an error when CancelError is set.
[[nodiscard]] bool dialog_cancelled(ControlObject& self, NativeFailure& failure) {
    if (property_flag(self, "cancelerror")) {
        failure = NativeFailure{wfc::comdlg32::kCancelled, "Cancel was selected"};
    }
    return true;
}

[[nodiscard]] bool show_file_dialog(Interpreter& in, ControlObject& self,
                                    const bool save, NativeFailure& failure) {
    ui::FileDialogRequest request;
    request.save = save;
    request.title = property_text(self, "dialogtitle");
    request.initial_directory = property_text(self, "initdir");
    request.file_name = property_text(self, "filename");
    request.filter = property_text(self, "filter");
    request.default_extension = property_text(self, "defaultext");
    request.filter_index = wfc::comdlg32::normalized_filter_index(
        property_whole(self, "filterindex"));
    request.flags = property_whole(self, "flags");
    bool supported = true;
    auto chosen = FormSupport::runtime(in).host->file_dialog(
        owner_window(self), request, supported);
    if (!supported) {
        // No dialogs: a scripted `answer open|save <path>` stands for the user.
        const auto answer = FormSupport::dialog_answer(in, save ? "save" : "open");
        if (answer.has_value() && !wfc::comdlg32::answer_cancels(*answer)) {
            chosen = ui::FileDialogResult{*answer, request.filter_index};
        }
    }
    if (!chosen.has_value() || chosen->file_name.empty()) {
        return dialog_cancelled(self, failure);
    }
    self.values["filename"] = Value{chosen->file_name};
    self.values["filetitle"] =
        Value{wfc::comdlg32::file_title(chosen->file_name)};
    self.values["filterindex"] =
        Value{static_cast<Int16>(chosen->filter_index)};
    return true;
}

[[nodiscard]] bool show_color_dialog(Interpreter& in, ControlObject& self,
                                     NativeFailure& failure) {
    bool supported = true;
    auto chosen = FormSupport::runtime(in).host->color_dialog(
        owner_window(self), property_whole(self, "color"),
        property_whole(self, "flags"), supported);
    if (!supported) {
        const auto answer = FormSupport::dialog_answer(in, "color");
        if (answer.has_value() && !wfc::comdlg32::answer_cancels(*answer)) {
            chosen = parse_number(*answer);
        }
    }
    if (!chosen.has_value()) {
        return dialog_cancelled(self, failure);
    }
    self.values["color"] = Value{static_cast<Integer>(*chosen)};
    return true;
}

[[nodiscard]] bool show_font_dialog(Interpreter& in, ControlObject& self,
                                    NativeFailure& failure) {
    const long flags = property_whole(self, "flags");
    if (!wfc::comdlg32::fonts_available(flags)) {
        failure = NativeFailure{wfc::comdlg32::kNoFonts, "No fonts exist"};
        return true;
    }
    ui::FontDialogRequest request;
    request.name = property_text(self, "fontname");
    request.size = FormSupport::number_of(self, "fontsize");
    request.bold = property_flag(self, "fontbold");
    request.italic = property_flag(self, "fontitalic");
    request.strikethrough = property_flag(self, "fontstrikethru");
    request.underline = property_flag(self, "fontunderline");
    request.color = property_whole(self, "color");
    request.flags = flags;
    bool supported = true;
    auto chosen = FormSupport::runtime(in).host->font_dialog(
        owner_window(self), request, supported);
    if (!supported) {
        // `answer font Name,Size,Bold,Italic` (Bold and Italic are 0 or 1).
        const auto answer = FormSupport::dialog_answer(in, "font");
        if (answer.has_value() && !wfc::comdlg32::answer_cancels(*answer)) {
            ui::FontDialogRequest scripted = request;
            const auto font = wfc::comdlg32::scripted_font(
                {request.name, request.size, request.bold, request.italic},
                *answer);
            scripted.name = font.name;
            scripted.size = font.size;
            scripted.bold = font.bold;
            scripted.italic = font.italic;
            chosen = scripted;
        }
    }
    if (!chosen.has_value()) {
        return dialog_cancelled(self, failure);
    }
    self.values["fontname"] = Value{chosen->name};
    self.values["fontsize"] = Value{static_cast<float>(chosen->size)};
    self.values["fontbold"] = Value{chosen->bold};
    self.values["fontitalic"] = Value{chosen->italic};
    self.values["fontstrikethru"] = Value{chosen->strikethrough};
    self.values["fontunderline"] = Value{chosen->underline};
    self.values["color"] = Value{static_cast<Integer>(chosen->color)};
    return true;
}

// `ShowPrinter` (REQ-0007; WFC REQ-0321): the Print dialog, with the program's Printer
// selected. The choice goes back into Copies, FromPage, ToPage, Flags,
// Orientation and hDC; with PrinterDefault (the default) the chosen printer
// becomes the program's `Printer`, with that orientation and number of
// copies (VB6 makes it the system's default printer too; WFC leaves the
// system alone). Without dialogs a scripted `answer printer <name>[,copies[,
// orientation]]` stands for the user.
[[nodiscard]] bool show_printer_dialog(Interpreter& in, ControlObject& self,
                                       NativeFailure& failure) {
    const auto number = [&](const char* name, const long fallback) {
        const auto found = self.values.find(name);
        return found != self.values.end() && is_number(found->second)
                   ? static_cast<long>(as_double(found->second))
                   : fallback;
    };
    ui::PrinterDialogRequest request;
    request.flags = number("flags", 0);
    request.copies = number("copies", 1);
    request.from_page = number("frompage", 0);
    request.to_page = number("topage", 0);
    request.min_page = number("min", 0);
    request.max_page = number("max", 0);
    request.orientation = number("orientation", 1);
    const auto current = in.find_variable("printer");
    ControlObject* program_printer =
        current.value != nullptr ? control_of(*current.value) : nullptr;
    if (program_printer != nullptr && program_printer->printer != nullptr) {
        request.device = program_printer->printer->info().name;
    }
    bool supported = true;
    auto chosen = FormSupport::runtime(in).host->printer_dialog(
        owner_window(self), request, supported);
    if (!supported) {
        const auto answer = FormSupport::dialog_answer(in, "printer");
        if (answer.has_value() && !wfc::comdlg32::answer_cancels(*answer)) {
            ui::PrinterDialogResult scripted;
            scripted.flags = request.flags;
            scripted.copies = request.copies;
            scripted.from_page = request.from_page;
            scripted.to_page = request.to_page;
            scripted.orientation = request.orientation;
            std::stringstream fields(*answer);
            std::string field;
            for (int i = 0; std::getline(fields, field, ','); ++i) {
                if (i == 0) {
                    scripted.device = field;
                } else if (i == 1) {
                    scripted.copies = parse_number(field);
                } else if (i == 2) {
                    scripted.orientation = parse_number(field);
                }
            }
            chosen = scripted;
        }
    }
    if (!chosen.has_value()) {
        return dialog_cancelled(self, failure);
    }
    self.values["copies"] = Value{static_cast<Int16>(chosen->copies)};
    self.values["frompage"] = Value{static_cast<Int16>(chosen->from_page)};
    self.values["topage"] = Value{static_cast<Int16>(chosen->to_page)};
    self.values["flags"] = Value{static_cast<Integer>(chosen->flags)};
    self.values["orientation"] = Value{static_cast<Int16>(chosen->orientation)};
    self.values["hdc"] = Value{static_cast<Integer>(chosen->hdc)};
    const auto keep = self.values.find("printerdefault");
    const bool printer_default =
        keep == self.values.end() || !std::holds_alternative<bool>(keep->second) ||
        std::get<bool>(keep->second);
    if (!printer_default || current.value == nullptr) {
        return true;
    }
    for (const auto& info : printer_list(in)) {
        if (lower_text(info.name) != lower_text(chosen->device)) {
            continue;
        }
        Value printer = make_printer_object(in, info);
        ControlObject* object = control_of(printer);
        static_cast<void>(object->printer->set_setting(
            ui::PrinterSetting::copies, chosen->copies));
        static_cast<void>(object->printer->set_setting(
            ui::PrinterSetting::orientation, chosen->orientation));
        *current.value = std::move(printer);
        break;
    }
    return true;
}

[[nodiscard]] bool show_dialog(Interpreter& in, ControlObject& self,
                               const std::string& which,
                               NativeFailure& failure) {
    if (which == "showopen") {
        return show_file_dialog(in, self, false, failure);
    }
    if (which == "showsave") {
        return show_file_dialog(in, self, true, failure);
    }
    if (which == "showcolor") {
        return show_color_dialog(in, self, failure);
    }
    if (which == "showfont") {
        return show_font_dialog(in, self, failure);
    }
    if (which == "showprinter") {
        return show_printer_dialog(in, self, failure);
    }
    return true;  // ShowHelp
}

}  // namespace

std::optional<Value> Interpreter::form_dialog(
    const std::vector<Value>& arguments, const std::size_t offset) {
    static_cast<void>(offset);
    const auto text = [&](const std::size_t at) {
        if (at < arguments.size()) {
            if (const auto* held = std::get_if<std::string>(&arguments[at])) {
                return *held;
            }
        }
        return std::string{};
    };
    const auto number = [&](const std::size_t at) {
        return at < arguments.size()
                   ? static_cast<long>(as_double(arguments[at]))
                   : 0L;
    };
    const auto flag = [&](const std::size_t at) {
        if (at < arguments.size()) {
            if (const auto* held = std::get_if<bool>(&arguments[at])) {
                return *held;
            }
            return as_double(arguments[at]) != 0.0;
        }
        return false;
    };
    if (!execute_) {
        return Value{std::string{}};
    }
    const std::string kind = lower_text(text(0));
    auto& host = *FormSupport::runtime(*this).host;
    const ui::WindowId owner = host.focus();
    bool accepted = false;
    std::string file_name = text(3);
    long filter_index = wfc::comdlg32::normalized_filter_index(number(6));
    long color = number(8);
    std::string font_name = text(9);
    double font_size = std::max(1.0, arguments.size() > 10U ? as_double(arguments[10]) : 8.0);
    bool bold = flag(11);
    bool italic = flag(12);
    bool supported = true;
    if (kind == "open" || kind == "save") {
        ui::FileDialogRequest request;
        request.save = kind == "save";
        request.title = text(1);
        request.initial_directory = text(2);
        request.file_name = file_name;
        request.filter = text(4);
        request.default_extension = text(5);
        request.filter_index = filter_index;
        request.flags = number(7);
        // A scripted answer is used without showing the real dialog.
        const auto answer = form_dialog_answer(kind);
        std::optional<ui::FileDialogResult> chosen;
        if (answer.has_value()) {
            supported = false;
        } else {
            chosen = host.file_dialog(owner, request, supported);
        }
        if (!supported) {
            if (answer.has_value() && !wfc::comdlg32::answer_cancels(*answer)) {
                chosen = ui::FileDialogResult{*answer, filter_index};
            }
        }
        if (chosen.has_value() && !chosen->file_name.empty()) {
            accepted = true;
            file_name = chosen->file_name;
            filter_index = chosen->filter_index;
        }
    } else if (kind == "color") {
        const auto answer = form_dialog_answer("color");
        std::optional<long> chosen;
        if (answer.has_value()) {
            supported = false;
        } else {
            chosen = host.color_dialog(owner, color, number(7), supported);
        }
        if (!supported) {
            if (answer.has_value() && !wfc::comdlg32::answer_cancels(*answer)) {
                chosen = static_cast<long>(std::atof(answer->c_str()));
            }
        }
        if (chosen.has_value()) {
            accepted = true;
            color = *chosen;
        }
    } else if (kind == "font") {
        ui::FontDialogRequest request;
        request.name = font_name;
        request.size = font_size;
        request.bold = bold;
        request.italic = italic;
        request.color = color;
        request.flags = 0x1;  // screen fonts
        const auto answer = form_dialog_answer("font");
        std::optional<ui::FontDialogRequest> chosen;
        if (answer.has_value()) {
            supported = false;
        } else {
            chosen = host.font_dialog(owner, request, supported);
        }
        if (!supported) {
            if (answer.has_value() && !wfc::comdlg32::answer_cancels(*answer)) {
                ui::FontDialogRequest scripted = request;
                const auto font = wfc::comdlg32::scripted_font(
                    {request.name, request.size, request.bold, request.italic},
                    *answer);
                scripted.name = font.name;
                scripted.size = font.size;
                scripted.bold = font.bold;
                scripted.italic = font.italic;
                chosen = scripted;
            }
        }
        if (chosen.has_value()) {
            accepted = true;
            font_name = chosen->name;
            font_size = chosen->size;
            bold = chosen->bold;
            italic = chosen->italic;
            color = chosen->color;
        }
    }
    const char separator = '\x01';
    std::string result = accepted ? "1" : "0";
    result += separator + file_name;
    result += separator + std::to_string(filter_index);
    result += separator + std::to_string(color);
    result += separator + font_name;
    result += separator + std::to_string(font_size);
    result += separator + std::string(bold ? "1" : "0");
    result += separator + std::string(italic ? "1" : "0");
    return Value{std::move(result)};
}

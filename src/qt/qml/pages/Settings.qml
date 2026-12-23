// The way to each page of settings.
import QtQuick
import ".."

AppPage {
    title: T.title_activity_settings

    Section {
        ActionRow { title: T.x_audio; subtitle: T.x_audio_text; name: "volume_up"; arrow: true; onActivated: nav.open("settings:audio") }
        ActionRow { title: T.appearance_section_header; subtitle: T.x_appearance_text; name: "color_lens"; arrow: true; onActivated: nav.open("settings:appearance") }
        ActionRow { title: T.profiles_section_header; subtitle: T.profiles_summary; name: "headphones"; arrow: true; onActivated: nav.open("settings:profiles") }
        ActionRow { title: T.backup_settings; subtitle: T.x_backup_summary; name: "settings_backup_restore"; arrow: true; onActivated: nav.open("settings:backup") }
        ActionRow { title: T.misc_settings; subtitle: T.x_misc_text; name: "tune_vertical_variant"; arrow: true; onActivated: nav.open("settings:misc") }
        ActionRow { title: T.troubleshooting; subtitle: T.x_troubleshooting_text; name: "troubleshoot"; arrow: true; onActivated: nav.open("settings:troubleshooting") }
        ActionRow { title: T.about_settings; subtitle: T.x_about_text; name: "info"; arrow: true; onActivated: nav.open("settings:about") }
    }
}

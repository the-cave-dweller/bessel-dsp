// What can be done with the settings of each output, from the main screen.
import QtQuick
import ".."

AppPage {
    title: T.x_profiles_manage

    Note { text: T.x_profiles_manage_text }
    Section {
        ActionRow { title: T.device_profile_manage_copy; name: "content_copy"; onActivated: settings.copyProfile() }
        ActionRow { title: T.device_profile_manage_delete; name: "delete"; onActivated: settings.deleteProfiles() }
    }
    ProfileList {}
}

// The curve of an equalizer in the colours of the theme. By itself it shows
// the setting `kind`, which is its key; an editor gives it another `text`.
import QtQuick
import QtQuick.Controls.Material
import BesselDSP

CurveView {
    id: root

    text: dsp[kind]
    preamp: dsp.peq_preamp
    filter: dsp.eq_filter_type
    interpolation: dsp.eq_interpolation
    live: app.visible
    accent: theme.primary
    ink: root.Material.foreground
}

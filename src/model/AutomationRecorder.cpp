#include "AutomationRecorder.h"

namespace studoo
{
AutomationRecorder::AutomationRecorder (Project& p) : project (p)
{
    followProject();
}

AutomationRecorder::~AutomationRecorder()
{
    attached.removeListener (this);
}

void AutomationRecorder::followProject()
{
    if (attached == project.getState())
        return;
    attached.removeListener (this);
    attached = project.getState();
    attached.addListener (this);
    lastWritten.clear();
}

AutomationTarget AutomationRecorder::targetFor (const juce::ValueTree& tree, const juce::Identifier& property)
{
    using P = AutomationTarget::Param;
    AutomationTarget t;
    const bool channel = tree.hasType (ids::CHANNEL), track = tree.hasType (ids::TRACK);
    if (! channel && ! track)
        return t;
    for (int i = 0; i < (int) P::invalid; ++i)
    {
        const auto param = (P) i;
        if (param == P::bpm || AutomationTarget::paramId (param) != property)
            continue;
        const bool isChannelParam = param == P::volume || param == P::pan || AutomationTarget::isInstrumentParam (param);
        const bool isMixerParam = ! AutomationTarget::isInstrumentParam (param) || AutomationTarget::isMacro (param);
        if ((channel && ! isChannelParam) || (track && ! isMixerParam))
            continue;
        t.kind = channel ? AutomationTarget::Kind::channel : AutomationTarget::Kind::mixer;
        t.index = channel ? (int) tree[ids::uid] : (int) tree[ids::index];
        t.param = param;
        return t;
    }
    return t;
}

void AutomationRecorder::valueTreePropertyChanged (juce::ValueTree& tree, const juce::Identifier& property)
{
    if (! enabled || writing || isRolling == nullptr || position == nullptr || ! isRolling())
        return;
    const auto target = targetFor (tree, property);
    if (! target.isValid())
        return;
    const double v = tree[property];
    if (! std::isfinite (v))
        return;
    write (target, (float) v, position());
}

void AutomationRecorder::write (const AutomationTarget& target, float value, double time)
{
    const juce::ScopedValueSetter<bool> guard (writing, true);
    const auto key = target.toString();
    auto lanes = project.automation();
    auto lane = lanes.getChildWithProperty (ids::target, key);
    if (! lane.isValid())
    {
        lane = project.addAutomationLane (target);
        // La línea nueva empieza en el valor de antes; desde aquí manda lo que grabas
    }

    const float norm = AutomationTarget::toNormalised (target.param, value);
    auto& last = lastWritten[key];

    // Muy seguido del anterior: se ajusta ese punto en vez de llenar la línea de puntos
    if (last.point.isValid() && last.point.getParent() == lane && time >= last.time && time - last.time < 0.1)
    {
        last.point.setProperty (ids::value, norm, project.um());
        return;
    }

    // Lo que había entre el último punto grabado y ahora se sustituye
    const bool continuing = last.point.isValid() && time >= last.time && time - last.time < 64.0;
    const double from = continuing ? last.time + 1.0e-6 : time - 0.01;
    for (int i = lane.getNumChildren(); --i >= 0;)
    {
        auto pt = lane.getChild (i);
        const double t = pt[ids::time];
        if (pt.hasType (ids::POINT) && t >= from && t <= time + 1.0e-6)
            lane.removeChild (i, project.um());
    }

    juce::ValueTree pt (ids::POINT);
    pt.setProperty (ids::time, juce::jmax (0.0, time), nullptr);
    pt.setProperty (ids::value, norm, nullptr);
    int index = 0;
    while (index < lane.getNumChildren() && (double) lane.getChild (index)[ids::time] < time)
        ++index;
    lane.addChild (pt, index, project.um());
    last = { time, pt };
}
}

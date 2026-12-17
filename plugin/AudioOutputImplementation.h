/*
 * If not stated otherwise in this file or this component's LICENSE file the
 * following copyright and licenses apply:
 *
 * Copyright 2025 RDK Management
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#pragma once

#include "Module.h"
#include <interfaces/Ids.h>
#include <interfaces/IAudioOutput.h>
#include <interfaces/IConfiguration.h>
#include <interfaces/IDeviceSettingsAudio.h>
#include <interfaces/IHdmiCecSink.h>

#include <com/com.h>
#include <core/core.h>
#include <atomic>
#include <list>
#include <string>

// DSHelper: single COM-RPC link to the DeviceSettings plugin (IDeviceSettings root)
// plus all DS sub-interface headers and config-store helpers.
#include "DeviceSettingsInterface.h"

namespace WPEFramework {
namespace Plugin {

    class AudioOutputImplementation
        : public Exchange::IConfiguration
        , public Exchange::IAudioOutput
        , public DSHelper {

    public:
        AudioOutputImplementation(const AudioOutputImplementation&) = delete;
        AudioOutputImplementation& operator=(const AudioOutputImplementation&) = delete;

        AudioOutputImplementation();
        ~AudioOutputImplementation() override;

        BEGIN_INTERFACE_MAP(AudioOutputImplementation)
        INTERFACE_ENTRY(Exchange::IConfiguration)
        INTERFACE_ENTRY(Exchange::IAudioOutput)
        END_INTERFACE_MAP

        // IAudioOutput
        Core::hresult DolbyAtmosExperience(bool& enabled /* @out */) const override;
        Core::hresult Register(Exchange::IAudioOutput::INotification* notification) override;
        Core::hresult Unregister(const Exchange::IAudioOutput::INotification* notification) override;
        Core::hresult SetVolumeLevel(const string& audioPort, const uint32_t& volumeLevel, bool& success /* @out */) override;
		Core::hresult SetMuted(const string& audioPort, const bool muted, bool& success /* @out */) override;
		Core::hresult GetVolumeLevel(const string& audioPort, string& affectedAudioPort /* @out */, int& volumeLevel /* @out */, bool& success /* @out */) override;
		Core::hresult GetMuted(const string& audioPort, string& affectedAudioPort /* @out */, bool& muted /* @out */, bool& success /* @out */) override;

        // Exchange::IConfiguration
        uint32_t Configure(PluginHost::IShell* service) override;

    protected:
        // DSHelper lifecycle hooks — DeviceSettings (re-)activation / deactivation
        void OnDeviceSettingsActivated() override;
        void OnDeviceSettingsDeactivated() override;

    private:
        class HdmiCecSinkNotification : public Exchange::IHdmiCecSink::INotification {
        private:
            HdmiCecSinkNotification(const HdmiCecSinkNotification&) = delete;
            HdmiCecSinkNotification& operator=(const HdmiCecSinkNotification&) = delete;

        public:
            explicit HdmiCecSinkNotification(AudioOutputImplementation* parent)
                : _parent(*parent)
            {
                ASSERT(parent != nullptr);
            }
            ~HdmiCecSinkNotification() override = default;

            BEGIN_INTERFACE_MAP(HdmiCecSinkNotification)
            INTERFACE_ENTRY(Exchange::IHdmiCecSink::INotification)
            END_INTERFACE_MAP

            void ReportAudioDevicePowerStatus(const int powerStatus) override
            {
                _parent.ReportAudioDevicePowerStatus(powerStatus);
            }

            void ReportAudioStatusEvent(const int muteStatus, const int volumeLevel) override 
            {
                _parent.OnArcAudioStatusChanged(std::move(muteStatus), volumeLevel);
            }

            void ReportAudioDeviceConnectedStatus(const string status, const string audioDeviceConnected) override
            {
                _parent.OnAudioDeviceConnectedStatusEventHandler(std::move(status),  std::move(audioDeviceConnected));
            }

        private:
            AudioOutputImplementation& _parent;
        };

        // DS HDMI-In event delegate — a hot plug (e.g. ARC device) triggers a re-evaluation of the Atmos experience.
        class DSHDMIInNotification : public Exchange::IDeviceSettingsHDMIIn::INotification {
        private:
            DSHDMIInNotification(const DSHDMIInNotification&) = delete;
            DSHDMIInNotification& operator=(const DSHDMIInNotification&) = delete;

        public:
            explicit DSHDMIInNotification(AudioOutputImplementation& parent)
                : _parent(parent)
            {
            }
            ~DSHDMIInNotification() override = default;

            void OnHDMIInEventHotPlug(const Exchange::IDeviceSettingsHDMIIn::HDMIInPort port,
                                      const bool isConnected) override
            {
                _parent.OnHdmiInEventHotPlug(static_cast<int>(port), isConnected);
            }

            void OnHDMIInEventSignalStatus(const Exchange::IDeviceSettingsHDMIIn::HDMIInPort,
                                           const Exchange::IDeviceSettingsHDMIIn::HDMIInSignalStatus) override {}
            void OnHDMIInEventStatus(const Exchange::IDeviceSettingsHDMIIn::HDMIInPort, const bool) override {}
            void OnHDMIInVideoModeUpdate(const Exchange::IDeviceSettingsHDMIIn::HDMIInPort,
                                         const Exchange::IDeviceSettingsHDMIIn::HDMIVideoPortResolution&) override {}
            void OnHDMIInAllmStatus(const Exchange::IDeviceSettingsHDMIIn::HDMIInPort, const bool) override {}
            void OnHDMIInAVIContentType(const Exchange::IDeviceSettingsHDMIIn::HDMIInPort,
                                        const Exchange::IDeviceSettingsHDMIIn::HDMIInAviContentType) override {}
            void OnHDMIInVRRStatus(const Exchange::IDeviceSettingsHDMIIn::HDMIInPort,
                                   const Exchange::IDeviceSettingsHDMIIn::HDMIInVRRType) override {}

            BEGIN_INTERFACE_MAP(DSHDMIInNotification)
                INTERFACE_ENTRY(Exchange::IDeviceSettingsHDMIIn::INotification)
            END_INTERFACE_MAP

        private:
            AudioOutputImplementation& _parent;
        };

        // DS Audio event delegate — receives DeviceSettings audio notifications over
        // COM-RPC and forwards them to the parent implementation.
        class DSAudioNotification : public Exchange::IDeviceSettingsAudio::INotification {
        private:
            DSAudioNotification(const DSAudioNotification&) = delete;
            DSAudioNotification& operator=(const DSAudioNotification&) = delete;

        public:
            explicit DSAudioNotification(AudioOutputImplementation& parent)
                : _parent(parent)
            {
            }
            ~DSAudioNotification() override = default;

            void OnDolbyAtmosCapabilitiesChanged(
                Exchange::IDeviceSettingsAudio::DolbyAtmosCapability atmosCapability,
                bool status) override
            {
                _parent.dispatchEvent(EV_ATMOS_CAPABILITY_CHANGE,
                    ParamsType{ static_cast<int32_t>(atmosCapability), static_cast<int32_t>(status) });
            }

            void OnAudioModeEvent(
                Exchange::IDeviceSettingsAudio::AudioPortType audioPortType,
                Exchange::IDeviceSettingsAudio::StereoMode audioMode) override
            {
                _parent.dispatchEvent(EV_AUDIOMODE_CHANGE,
                    ParamsType{ static_cast<int32_t>(audioPortType), static_cast<int32_t>(audioMode) });
            }

            BEGIN_INTERFACE_MAP(DSAudioNotification)
                INTERFACE_ENTRY(Exchange::IDeviceSettingsAudio::INotification)
            END_INTERFACE_MAP

        private:
            AudioOutputImplementation& _parent;
        };

    private:
        enum Event {
            EV_AUDIOMODE_CHANGE = 0,
            EV_ATMOS_CAPABILITY_CHANGE,
            EV_REEVALUATE_ATMOS,
            EV_ATMOS_EXP_CHANGED,
            EV_ONVOLUMELEVEL_CHANGED,
	   	    EV_ONMUTESTATUS_CHANGED
        };

        // Event payload: (port type, stereo mode), (atmos capability, status) or (new dolbyAtmosExperience, unused) or (volumelevel, unused, audioPort) and (muteStatus, unused, audioPort)
        // depending on the event; unused for EV_REEVALUATE_ATMOS.
        // audioPort used by volume/mute events; empty otherwise
        struct ParamsType {
            int32_t first;
            int32_t second;
            string  audioPort;   
        };

        // Worker-pool job: carries (impl*, Event, ParamsType); calls impl->Dispatch() on a worker thread.
        class DispatchJob : public Core::IDispatch {
        protected:
            DispatchJob(AudioOutputImplementation* au, Event ev, const ParamsType& params)
                : _parent(au), _ev(ev), _params(params)
            {
                if (_parent != nullptr) {
                    _parent->AddRef();
                }
            }

        public:
            DispatchJob() = delete;
            DispatchJob(const DispatchJob&) = delete;
            DispatchJob& operator=(const DispatchJob&) = delete;
            ~DispatchJob() override
            {
                if (_parent != nullptr) {
                    _parent->Release();
                }
            }

            static Core::ProxyType<Core::IDispatch> Create(AudioOutputImplementation* au, Event ev, const ParamsType& params)
            {
                return Core::ProxyType<Core::IDispatch>(Core::ProxyType<DispatchJob>::Create(au, ev, params));
            }

            void Dispatch() override { _parent->Dispatch(_ev, _params); }

        private:
            AudioOutputImplementation* _parent;
            Event _ev;
            const ParamsType _params;
        };

    private:
        // DeviceSettings COM-RPC query helpers
        uint32_t AtmosMetadata(bool& supported) const;
        uint32_t SoundMode(Exchange::IAudioOutput::AudioModes& mode) const;

        bool EvaluateCurrentAtmosExperience(Exchange::IAudioOutput::AudioModes mode, bool cap) const;

        void SendNotify(bool dolbyAtmosExperience);
        void SendVolumeLevelNotify(const string& audioPort, uint32_t volumeLevel);
        bool GetArcStatus();
        string getDefaultAudioPort(const string& audioPort);
        void SendMuteStatusNotify(const string& audioPort, bool muted);
        void NotifyIfAtmosExperienceChanged(Exchange::IAudioOutput::AudioModes mode, bool cap);
        void ReevaluateAtmosExperience();
        void OnHdmiInEventHotPlug(int port, bool isConnected);
        void onAudioModeChanged(Exchange::IDeviceSettingsAudio::AudioPortType audioPortType,
                                Exchange::IDeviceSettingsAudio::StereoMode audioMode);
        void onAtmosCapabilitiesChanged(Exchange::IDeviceSettingsAudio::DolbyAtmosCapability atmosCapability,
                                        bool status);
        void ReportAudioDevicePowerStatus(const int powerStatus);
        void OnArcAudioStatusChanged(int muteStatus, int volumeLevel);
        void OnAudioDeviceConnectedStatusEventHandler(string status, string audioDeviceConnected);
        void Dispatch(Event ev, const ParamsType& params);
        void dispatchEvent(Event ev, const ParamsType& params);

    private:
        mutable Core::CriticalSection _adminLock;

        // Last value reported; used only to detect changes for notification. Guarded by _adminLock.
        bool _dolbyAtmosExperience{false};
        std::atomic<bool> _dsActivated{false};

        // Only the first ReportAudioDevicePowerStatus after boot triggers a re-evaluation; later reports are frequent.
        std::atomic<bool> _externalArcEnabled{false};

        // Observer list
        std::list<Exchange::IAudioOutput::INotification*> _observers;

        // DeviceSettings event delegates (COM-RPC); constructed in the constructor initializer list
        Core::Sink<DSAudioNotification> _dsAudioNotification;
        Core::Sink<DSHDMIInNotification> _dsHdminNotification;

        // HdmiCecSink (optional) and its notification
        Exchange::IHdmiCecSink* _hdmiCecSink{nullptr};
        Core::Sink<HdmiCecSinkNotification> _hdmiCecSinkNotification;
    };

} // namespace Plugin
} // namespace WPEFramework


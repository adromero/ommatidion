import CoreImage.CIFilterBuiltins
import SwiftUI

struct RadioScreen: View {
    let watch: Watch
    @State private var channel = 0
    @State private var draft = ""
    @State private var setup = false
    @FocusState private var typing: Bool

    var body: some View {
        VStack(spacing: 0) {
            if let r = watch.radio {
                bar(r)
                list(r)
                if r.on { writer(r) } else { Key(label: "Turn the radio on", color: Ink.red) { change { $0.on = true } }.padding() }
            } else {
                Spacer()
                Text(watch.state == .joined ? (watch.radioOld ? "Update the watch to version 0.6.0 to use the radio from here." : "Asking the watch") : "The watch is not joined. Keep it close.").multilineTextAlignment(.center).padding()
                Spacer()
            }
        }
        .foregroundStyle(Ink.pale)
        .background(Ink.back)
        .navigationTitle(watch.radio?.net.title ?? "Radio")
        .navigationBarTitleDisplayMode(.inline)
        .toolbar { if watch.radio != nil { Button("Setup", systemImage: "slider.horizontal.3") { setup = true } } }
        .sheet(isPresented: $setup) { if let r = watch.radio { RadioSetup(watch: watch, edit: r).tint(Ink.green) } }
        .onAppear { watch.lookAtRadio(true) }
        .onDisappear { watch.lookAtRadio(false) }
        .onChange(of: watch.radio?.net) { channel = 0 }
        .onChange(of: watch.radio?.here.count) { _, n in if channel >= n ?? 0 { channel = 0 } }
    }

    private func change(_ f: (inout Radio) -> Void) { if var r = watch.radio { f(&r); watch.set(r) } }

    private func bar(_ r: Radio) -> some View {
        ScrollView(.horizontal, showsIndicators: false) {
            HStack(spacing: 8) {
                ForEach(Array(r.here.enumerated()), id: \.offset) { i, c in
                    Button { channel = i } label: {
                        Label(r.title(c), systemImage: c.isOpen(r.net) ? "globe" : "lock.fill").font(.system(.subheadline, design: .monospaced)).lineLimit(1)
                            .padding(.horizontal, 12).frame(minHeight: 44)
                            .background(i == channel ? Ink.red : Ink.panel, in: .rect(cornerRadius: 8)).foregroundStyle(i == channel ? Ink.back : Ink.pale)
                    }.buttonStyle(.plain)
                }
            }.padding(.horizontal).padding(.vertical, 8)
        }
    }

    private func list(_ r: Radio) -> some View {
        let here = watch.posts.filter { $0.channel == channel }.reversed()
        return ScrollView {
            LazyVStack(alignment: .leading, spacing: 12) {
                if here.isEmpty { Text(r.on ? "Listening on \(String(format: "%.3f", Double(r.tuned) / 1000)) MHz. No texts yet." : "The radio is off.").foregroundStyle(Ink.pale.opacity(0.8)).padding(.top, 40).frame(maxWidth: .infinity) }
                ForEach(Array(here)) { p in
                    VStack(alignment: .leading, spacing: 4) {
                        HStack { Text(p.mine ? "You" : p.who.isEmpty ? "Unknown" : p.who).foregroundStyle(p.mine ? Ink.green : Ink.red).lineLimit(1); Spacer(); Text(p.at, style: .time).foregroundStyle(Ink.pale.opacity(0.7)) }.font(.system(.subheadline, design: .monospaced))
                        Text(p.text).textSelection(.enabled)
                        Text(p.status).font(.footnote).foregroundStyle(Ink.pale.opacity(0.7))
                    }
                    .frame(maxWidth: .infinity, alignment: .leading).padding(12).background(Ink.panel, in: .rect(cornerRadius: 10))
                }
            }.padding(.horizontal)
        }.defaultScrollAnchor(.bottom, for: .sizeChanges).scrollDismissesKeyboard(.interactively)
    }

    private func room(_ r: Radio) -> Int { r.net == .core ? 158 - r.name.utf8.count : 200 }

    private func writer(_ r: Radio) -> some View {
        let text = Talk.clean(draft, most: 400), left = room(r) - text.utf8.count, open = r.here.indices.contains(channel) && r.here[channel].isOpen(r.net)
        return VStack(alignment: .leading, spacing: 4) {
            HStack {
                TextField(open ? "Anyone near can read this" : "Private channel", text: $draft, axis: .vertical).lineLimit(1...4).focused($typing).padding(10).background(Ink.panel, in: .rect(cornerRadius: 8))
                Button("Send", systemImage: "arrow.up") { watch.say(text, on: channel); draft = "" }
                    .labelStyle(.iconOnly).font(.title2).frame(width: 48, height: 48).background(Ink.red, in: .rect(cornerRadius: 8)).foregroundStyle(Ink.back)
                    .disabled(text.isEmpty || left < 0 || watch.state != .joined)
            }
            if left < 40 { Text(left < 0 ? "Too long by \(-left)" : "\(left) left").font(.footnote).foregroundStyle(left < 0 ? Ink.red : Ink.pale) }
        }.padding()
    }
}

struct RadioSetup: View {
    let watch: Watch
    @State var edit: Radio
    @State private var adding = false
    @State private var showing: Channel?
    @State private var mhz = ""
    @Environment(\.dismiss) private var dismiss

    var body: some View {
        NavigationStack {
            Form {
                Section {
                    Toggle("Radio on", isOn: $edit.on)
                    Picker("Network", selection: $edit.net) { ForEach(Radio.Net.allCases) { Text($0.title).tag($0) } }
                    LabeledContent("Your name") { TextField("Name", text: $edit.name).multilineTextAlignment(.trailing) }
                } footer: { Text("The watch has one radio, so it hears one network at a time. Others see your name when you send.") }
                channels
                if edit.net == .tastic { tastic } else { core }
                if let t = edit.trouble { Text(t).foregroundStyle(Ink.red) }
            }
            .navigationTitle("Radio setup")
            .navigationBarTitleDisplayMode(.inline)
            .toolbar {
                ToolbarItem(placement: .cancellationAction) { Button("Cancel") { dismiss() } }
                ToolbarItem(placement: .confirmationAction) { Button("Save") { watch.set(edit); dismiss() }.disabled(edit.trouble != nil || watch.state != .joined) }
            }
            .sheet(isPresented: $adding) { AddChannel(radio: $edit).tint(Ink.green) }
            .sheet(item: $showing) { ShareChannel(channel: $0, radio: edit).tint(Ink.green) }
            .onAppear { mhz = String(format: "%.3f", Double(edit.khz) / 1000) }
        }
    }

    private var channels: some View {
        Section {
            ForEach(edit.here) { c in
                Button { showing = c } label: {
                    HStack { Text(edit.title(c)).foregroundStyle(Ink.pale); Spacer(); Text(c.isOpen(edit.net) ? "Open" : "Private").foregroundStyle(c.isOpen(edit.net) ? Ink.amber : Ink.green) }
                }.deleteDisabled(edit.here.count < 2)
            }
            .onDelete { edit.channels[edit.net]?.remove(atOffsets: $0) }
            .onMove { edit.channels[edit.net]?.move(fromOffsets: $0, toOffset: $1) }
            if edit.here.count < Radio.most { Button("Add a channel", systemImage: "plus") { adding = true } }
        } header: { HStack { Text("Channels"); Spacer(); EditButton().font(.footnote) } } footer: {
            Text(edit.net == .tastic ? "The first channel sets the frequency. Tap a channel to share it." : "Tap a channel to share it.")
        }
    }

    private var tastic: some View {
        Section {
            Picker("Speed", selection: $edit.preset) { ForEach(Radio.presets, id: \.0) { Text($0.1).tag($0.0) } }.onChange(of: edit.preset) { edit.slot = 0 }
            Picker("Frequency slot", selection: $edit.slot) { Text("Automatic").tag(0); ForEach(1...edit.slots, id: \.self) { Text("\($0)").tag($0) } }
        } footer: { Text("Radios only hear each other with the same speed and slot. Most people use LongFast with automatic.") }
    }

    private var core: some View {
        Section {
            LabeledContent("Frequency (MHz)") { TextField("MHz", text: $mhz).keyboardType(.decimalPad).multilineTextAlignment(.trailing).onChange(of: mhz) { edit.khz = Int(((Double(mhz.replacingOccurrences(of: ",", with: ".")) ?? 0).clamped(0, 9999) * 1000).rounded()) } }
            Picker("Bandwidth", selection: $edit.bw) { Text("62.5 kHz").tag(625); Text("125 kHz").tag(1250); Text("250 kHz").tag(2500); Text("500 kHz").tag(5000) }
            Picker("Spreading factor", selection: $edit.sf) { ForEach(7...12, id: \.self) { Text("\($0)").tag($0) } }
            Picker("Coding rate", selection: $edit.cr) { ForEach(5...8, id: \.self) { Text("4/\($0)").tag($0) } }
            Button("Use the USA and Canada settings") { edit.khz = 910525; edit.bw = 625; edit.sf = 7; edit.cr = 5; mhz = "910.525" }
        } footer: { Text("All radios of a group need the same four settings.") }
    }
}

extension Double { func clamped(_ a: Double, _ b: Double) -> Double { min(max(self, a), b) } }

struct AddChannel: View {
    @Binding var radio: Radio
    @State private var link = ""
    @State private var tag = ""
    @State private var name = ""
    @State private var key = ""
    @State private var trouble = ""
    @State private var offer: Invite.Found?
    @Environment(\.dismiss) private var dismiss

    var body: some View {
        NavigationStack {
            Form {
                Section("From a link") {
                    TextField(radio.net == .tastic ? "https://meshtastic.org/e/#…" : "meshcore://channel/add?…", text: $link).textInputAutocapitalization(.never).autocorrectionDisabled()
                    PasteButton(payloadType: String.self) { s in Task { @MainActor in if let t = s.first { link = t } } }
                    Button("Add from link") { fromLink() }.disabled(link.isEmpty)
                }
                if radio.net == .core {
                    Section { TextField("#hiking", text: $tag).textInputAutocapitalization(.never).autocorrectionDisabled(); Button("Join") { add([.hashtag(tag)]) }.disabled(Channel.hashtag(tag).name.count < 2) } header: { Text("Join a hashtag") } footer: { Text("Anyone who knows the hashtag can read it.") }
                }
                Section {
                    TextField("Name", text: $name).autocorrectionDisabled()
                    TextField("Key (leave empty to make a new one)", text: $key).textInputAutocapitalization(.never).autocorrectionDisabled()
                    Button(key.isEmpty ? "Make a private channel" : "Add") { byHand() }.disabled(Talk.clean(name).isEmpty)
                } header: { Text("By name") } footer: { Text("Share a new channel from the channel list so others can join.") }
                if !trouble.isEmpty { Text(trouble).foregroundStyle(Ink.red) }
            }
            .navigationTitle("Add a channel")
            .navigationBarTitleDisplayMode(.inline)
            .toolbar { ToolbarItem(placement: .cancellationAction) { Button("Cancel") { dismiss() } } }
            .alert("Change the radio settings too?", isPresented: Binding(get: { offer != nil }, set: { if !$0 { offer = nil } }), presenting: offer) { f in
                Button("Change") { radio.preset = f.preset ?? 0; radio.slot = f.slot ?? 0; add(f.channels) }
                Button("Only add") { add(f.channels) }
                Button("Cancel", role: .cancel) {}
            } message: { f in Text("This link uses \(Radio.presets.first { $0.0 == f.preset }?.1 ?? "other settings")\((f.slot ?? 0) > 0 ? ", slot \(f.slot!)" : ""). Without the same settings you will not hear its radios.") }
        }
    }

    private func fromLink() {
        guard let f = Invite.read(link) else { trouble = "This is not a channel link."; return }
        guard f.net == radio.net else { trouble = "This link is for \(f.net.title). Choose that network first."; return }
        var will = radio
        will.preset = f.preset ?? radio.preset
        will.slot = f.slot ?? radio.slot
        if f.preset != nil, will.preset != radio.preset || will.tunedSlot != radio.tunedSlot { offer = f } else { add(f.channels) }
    }

    private func byHand() {
        if key.isEmpty { add([.secret(name, net: radio.net)]); return }
        guard let k = Data(key: key), radio.net == .tastic || k.count >= 16 else { trouble = "This key does not look right. It is 32 or 64 letters and digits, or base64."; return }
        add([Channel(name: Talk.clean(name, most: radio.net == .tastic ? 11 : 32), key: k)])
    }

    private func add(_ c: [Channel]) {
        let new = c.filter { !radio.here.contains($0) }
        guard !new.isEmpty else { trouble = "You already have this channel."; return }
        guard radio.here.count + new.count <= Radio.most else { trouble = "The watch holds \(Radio.most) channels. Remove one first."; return }
        radio.channels[radio.net, default: []] += new
        dismiss()
    }
}

struct ShareChannel: View {
    let channel: Channel
    let radio: Radio
    @Environment(\.dismiss) private var dismiss

    var body: some View {
        NavigationStack {
            VStack(spacing: 20) {
                if let u = Invite.link(channel, radio) {
                    if let i = code(u.absoluteString) { Image(uiImage: i).interpolation(.none).resizable().scaledToFit().frame(maxWidth: 280).padding(12).background(.white, in: .rect(cornerRadius: 10)).accessibilityLabel("QR code for this channel") }
                    Text(channel.isOpen(radio.net) ? "An open channel. Anyone can join." : "Anyone with this code can read the channel. Only give it to people you trust.").multilineTextAlignment(.center)
                    ShareLink(item: u.absoluteString)
                }
                Spacer()
            }
            .padding()
            .frame(maxWidth: .infinity)
            .navigationTitle(radio.title(channel))
            .navigationBarTitleDisplayMode(.inline)
            .toolbar { ToolbarItem(placement: .confirmationAction) { Button("Done") { dismiss() } } }
        }
    }

    private func code(_ s: String) -> UIImage? {
        let f = CIFilter.qrCodeGenerator()
        f.message = Data(s.utf8)
        guard let o = f.outputImage, let c = CIContext().createCGImage(o, from: o.extent) else { return nil }
        return UIImage(cgImage: c)
    }
}

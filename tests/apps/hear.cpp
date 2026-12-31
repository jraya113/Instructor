// Hears the commands in files with 16000 samples per second, 16 bits and one channel, without a header.
// Used by speak_and_hear.ps1:  instructor_hear one.raw two.raw

#include "voice_control.hpp"

#include <QCoreApplication>
#include <QFile>

#include <cstring>
#include <iostream>

int main(int argc, char* argv[]) {
    QCoreApplication app(argc, argv);
    const auto recognizer = instructor::shared::MakeRecognizer(instructor::voice::App::Author);
    if (!recognizer->IsAvailable()) {
        std::cerr << "The recognizer does not work here.\n";
        return 1;
    }
    for (const QString& path : QCoreApplication::arguments().mid(1)) {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) {
            return 1;
        }
        const QByteArray bytes = file.readAll();
        std::vector<std::int16_t> samples(static_cast<std::size_t>(bytes.size()) / sizeof(std::int16_t));
        std::memcpy(samples.data(), bytes.constData(), samples.size() * sizeof(std::int16_t));
        const auto heard = recognizer->Transcribe(samples);
        const auto command = instructor::voice::ParseSpeech(heard.text);
        std::cout << static_cast<int>(command.action) << '|' << command.number << '|' << command.text << '|' << command.setting << '|' << heard.text << '\n';
    }
    return 0;
}

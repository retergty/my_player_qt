#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include "MyPlayer.h"
#include <iostream>
#include "Config.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    std::unique_ptr<MyPlayer> player_p{nullptr};
    std::unique_ptr<AudioOutputALSA> audio_output{nullptr};
    std::unique_ptr<VideoWidget> video_widget{nullptr};

    if(argc == 2)
    {
        player_p = std::make_unique<MyPlayer>();
        std::string filename{argv[1]};

        audio_output = std::make_unique<AudioOutputALSA>();
        video_widget = std::make_unique<VideoWidget>();

        video_widget->resize(800, 600);
        video_widget->show();

        if(player_p->open(filename,audio_output.get(),video_widget.get())!=0)
        {
            std::cout << "player_p->open " << __LINE__ <<std::endl;
        }

        std::cout << "start " << std::endl;
        player_p->start();
    }
    else
    {
        std::cout << "error input argc " << std::endl;
    }

    return app.exec();
}

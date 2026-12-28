#define STB_IMAGE_IMPLEMENTATION
#include <gameEngine.h>
#include <filesystem>
#include "haunt/session.h"
#include "../../tests/haunt_playtest.h"

class ExampleGame : public gameConfig
{
public:
    bool smoke = false;
    bool replay = false;
    std::optional<haunt::Playtest> test;
    void loadConfig(gameEngine& engine) override
    {
        engine.setInitialNodeModelMatrix(
            "PROP_Corridor_Photo_3_147",
            glm::transpose(glm::mat4{
                -1.0f, 0.0f, 0.0f, 6.550f,
                0.0f, 1.0f, 0.0f, 2.227f,
                0.0f, 0.0f, -1.0f, -7.8f,
                0.0f, 0.0f, 0.0f, 1.0f
            })
        );
        engine.setInitialNodeModelMatrix(
            "BSMT_Prop_Main_SumpCover_286",
            glm::mat4{
                0.944693208f, 0.0f, -0.0660593808f, 0.0f,
                0.0f, 0.584999979f, 0.0f, 0.0f,
                0.130793378f, 0.0f, 1.87043262f, 0.0f,
                5.4891181f, -2.79999995f, -1.45561993f, 1.0f
            }
        );
        engine.setInitialNodeModelMatrix(
            "BSMT_Pipes_Main_246",
            glm::mat4{
                1.0f, 0.0f, 0.0f, 0.0f,
                0.0f, 1.0f, 0.0f, 0.0f,
                0.0f, 0.0f, 1.0f, 0.0f,
                7.69134998f, -1.70000005f, -4.3375001f, 1.0f
            }
        );
    }

    void onUpdate(gameEngine& engine) override
    {
        if (test) test->run();
        else session->update();

        engine.text(
            "X: " + std::to_string(engine.getPos().x)
                + " Y: " + std::to_string(engine.getPos().y)
                + " Z: " + std::to_string(engine.getPos().z),
            60.0f,
            1150.0f,
            0.5f
        );

        auto target = engine.getFocusedObject();
        if (target)
            engine.text(*target, 60.0f, 60.0f, 0.5f);

        if (smoke) {
            if (++frames == 2) {
                // Verify that the shipped scene supports the corridor encounter.
                haunt::Controller probe(1);
                haunt::Frame input{{2,-7},1};
                probe.tick(*session,input,0);
                input.shot=true;
                probe.tick(*session,input,3);
                probe.tick(*session,input,0.8);
                if (probe.state!=haunt::State::Approach)
                    std::cerr<<"ERROR::Haunt corridor route unavailable\n";
                session->capture(probe);
                auto drawn=engine.ghost->getPos();
                if (haunt::distance(probe.ghost,{drawn.x,drawn.z})>0.001)
                    std::cerr<<"ERROR::Haunt photo position mismatch\n";
                const std::string lamp="CEIL_Fixture_Corridor_B_75";
                auto initial=session->light(lamp);
                if (!initial || !session->toggleLight(lamp) || session->light(lamp)==initial ||
                    !session->toggleLight(lamp) || session->light(lamp)!=initial)
                    std::cerr<<"ERROR::Haunt lamp toggle failed\n";
                if (!session->toggleDoor("ARCH_Door_Bedroom_35") ||
                    session->open("ARCH_Door_Bedroom_35") ||
                    !session->toggleDoor("ARCH_Door_Bedroom_35"))
                    std::cerr<<"ERROR::Haunt animated door guard failed\n";
            }
            if (frames>=3) glfwSetWindowShouldClose(engine.window,true);
        }

        switch(engine.getCamPos())
        {
            case(ROOMTAG::CORRIDOR):
            {
                engine.text("CORRIDOR", 300.0f, 300.0f, 1.2f);
                break;
            }
            case(ROOMTAG::BATHROOM):
            {
                engine.text("BATHROOM", 300.0f, 300.0f, 1.2f);
                break;
            }
            case(ROOMTAG::BEDROOM):
            {
                engine.text("BEDROOM", 300.0f, 300.0f, 1.2f);
                break;
            }
            case(ROOMTAG::KITCHEN):
            {
                engine.text("KITCHEN", 300.0f, 300.0f, 1.2f);
                break;
            }
            case(ROOMTAG::LIVINGROOM):
            {
                engine.text("LIVINGROOM", 300.0f, 300.0f, 1.2f);
                break;
            }
            case(ROOMTAG::OUTDOOR):
            {
                engine.text("OUTDOOR", 300.0f, 300.0f, 1.2f);
                break;
            }
            case(ROOMTAG::UNILITYROOM):
            {
                engine.text("UNILITYROOM", 300.0f, 300.0f, 1.2f);
                break;
            }
            case(ROOMTAG::HALL):
            {
                engine.text("HALL", 300.0f, 300.0f, 1.2f);
                break;
            }
            case(ROOMTAG::BSMT_MAINHALL):
            {
                engine.text("BSMT_MAINHALL", 300.0f, 300.0f, 1.2f);
                break;
            }
            case(ROOMTAG::BSMT_CORRIDOR):
            {
                engine.text("BSMT_CORRIDOR", 300.0f, 300.0f, 1.2f);
                break;
            }
            case(ROOMTAG::BSMT_STORAGE):
            {
                engine.text("BSMT_STORAGE", 300.0f, 300.0f, 1.2f);
                break;
            }
            case(ROOMTAG::BSMT_WORKSHOP):
            {
                engine.text("BSMT_WORKSHOP", 300.0f, 300.0f, 1.2f);
                break;
            }
            case(ROOMTAG::BSMT_ELEC):
            {
                engine.text("BSMT_ELEC", 300.0f, 300.0f, 1.2f);
                break;
            }
            case(ROOMTAG::OUTOFMAP):
            {
                engine.text("OUTOFMAP", 300.0f, 300.0f, 1.2f);
                break;  
            }
        }
    }

    void onStart(gameEngine& engine)override
    {
        session.emplace(engine);
        if (replay) test.emplace(*session);
        engine.loadPhotoTexture("", "skybox/front.png");
    }
private:
    int frames=0;
    std::optional<haunt::Session> session;
};

int main(int argc, char** argv)
{
    // The launcher and CTest both start outside the asset directory.
    std::filesystem::current_path(std::filesystem::absolute(argv[0]).parent_path());
    const bool smoke=argc>1 && std::string(argv[1])=="--smoke-test";
    const bool replay=argc>1 && std::string(argv[1])=="--haunt-playtest";
    if ((smoke || replay) && glfwInit()) glfwWindowHint(GLFW_VISIBLE,GLFW_FALSE);
    gameEngine engine;
    ExampleGame game;
    game.smoke=smoke;
    game.replay=replay;
    engine.active(game);
    return game.test && game.test->failed ? 1 : 0;
}

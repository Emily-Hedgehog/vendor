#define STB_IMAGE_IMPLEMENTATION
#include <gameEngine.h>

class ExampleGame : public gameConfig
{
public:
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
        if (engine.getKeyPressedThisMoment(GLFW_KEY_E))
            engine.toggleFlashlight();

        if (engine.getKeyPressedThisMoment(GLFW_KEY_F))
        {
            auto target = engine.getFocusedObject();
            if (target)
                engine.toggleDoor(*target);
        }

        if (engine.getKeyPressedThisMoment(GLFW_KEY_G))
        {
               engine.change_red();
               engine.setMoveMode(10.0f);
        }

        if (engine.getKeyPressedThisMoment(GLFW_KEY_Q))
        {
            auto target = engine.getFocusedObject();
            if (target)
            {
                if (*target == "ARCH_SwitchesSockets_65")
                    engine.toggleLight(*target);
                else
                    engine.get_obj(10.0f);
            }
        }

        if (engine.getKeyPressed(GLFW_KEY_Q))
        {
            auto target = engine.getFocusedObject();
            if (target && *target == "PROP_Corridor_Photo_3_147")
                engine.changeStateofSubWindow("", true);
        }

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

        if (engine.getKeyPressedThisMoment(GLFW_KEY_K))
        {
            engine.takePhotoNow();
        }

        if (engine.getKeyPressed(GLFW_KEY_TAB))
        {
            engine.changeStateofSubWindow("Ghost", true);
        }
    }

    void onStart(gameEngine& engine)override
    {
        engine.loadPhotoTexture("", "skybox/front.png");
    }
    private:
    //std::map<std::string,std::string>
};

int main()
{
    gameEngine engine;
    ExampleGame game;
    engine.active(game);
    return 0;
}

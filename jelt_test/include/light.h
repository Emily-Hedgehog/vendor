#include<engine.h>
#include<map>
class lights  
{
    public:
    std::map<std::pair<std::string,glm::mat4>,bool> controller;
};
#include "backend.h"
#include <rapidjson/document.h>
#include <rapidjson/writer.h>
#include <rapidjson/stringbuffer.h>
#include <stdexcept>
#include "monologue.h"

namespace spirit {
namespace {
std::string instructions(const Cue& cue){
    std::string intro =
        "你是十年无人居住的老宅里独自低语的亡灵。你听不见任何人的声音。"
        "保留此刻的情绪和意象，换一个细节，不能照抄原句。写一句第一人称、简体中文的自言自语，最多二十字。"
        "压低情绪，流露怨恨、孤独或恐惧。不要回答、提问、寒暄、提示玩法或解释。"
        "只输出台词，不要引号、角色名、动作、旁白、思考过程或未揭晓的情节。";
    switch(cue.chapter){
    case Chapter::Memories: intro+="一楼。只记得童年的照片、旧书与走廊。";break;
    case Chapter::OldPhoto: intro+="一楼走廊。旧照片已经被找到，不能透露身份和结局。";break;
    case Chapter::Sealed: intro+="地下室。记忆被封存，门锁和脚步声令人不安。";break;
    case Chapter::Rebirth: intro+="测试已经结束，却还在同一间老宅。";break;
    case Chapter::Stairs: intro+="楼梯。木板后传来低语，曾经的承诺开始动摇。";break;
    }
    intro+="念头来自"+cue.motif+"。";
    intro+=cue.flashlight ? "手电亮着。" : "手电熄着。";
    intro+="避免重复最近的独白：";
    for (const auto& line : cue.recent) intro+=line+" ";
    return intro+"现在心里的念头："+cue.seed;
}

std::string payload(const std::string& model, const Cue& cue){
    rapidjson::StringBuffer buf;
    rapidjson::Writer<rapidjson::StringBuffer> w(buf);
    const auto prompt = instructions(cue);
    w.StartObject();w.Key("model");w.String(model.c_str());
    w.Key("think");w.Bool(false);w.Key("stream");w.Bool(false);
    w.Key("prompt");w.String(prompt.data(),static_cast<unsigned>(prompt.size()));
    w.Key("options");w.StartObject();
    w.Key("num_ctx");w.Int(2048);w.Key("num_predict");w.Int(64);
    w.Key("temperature");w.Double(.65);w.EndObject();w.EndObject();
    return {buf.GetString(),buf.GetSize()};
}

class Ollama final : public LanguageModule {
    std::string model;
public:
    explicit Ollama(std::string name):model(std::move(name)){}
    std::string generate(const Cue& r) override {
        auto result = http::post({L"127.0.0.1", L"/api/generate", 11434, false, 45000}, payload(model, r));
        rapidjson::Document doc;
        doc.Parse<rapidjson::kParseValidateEncodingFlag>(result.data(),result.size());
        if(doc.HasParseError() || !doc.IsObject() || !doc.HasMember("response") ||
           !doc["response"].IsString() || !doc.HasMember("done") || !doc["done"].IsTrue())
            throw std::runtime_error("Incomplete monologue");
        return {doc["response"].GetString(),doc["response"].GetStringLength()};
    }
};
}
std::shared_ptr<LanguageModule> localModel(std::string name){
    return std::make_shared<Ollama>(std::move(name));
}
} // namespace spirit

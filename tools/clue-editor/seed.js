const SEED = {
  "catalog": {
    "schemaVersion": 1,
    "inventoryCapacity": 24,
    "basementRule": {
      "minimumGrowthCollected": 10,
      "requiredItemIds": [
        "photo_childhood",
        "book_father_diary",
        "paper_letter_home"
      ]
    },
    "items": [
      {
        "id": "photo_childhood",
        "name": "童年的合影",
        "category": "photo",
        "chapter": "memories",
        "pickupPrompt": "拾取「童年的合影」",
        "viewText": "照片里的孩子站在老宅门前，身后的女人把手轻轻搭在他肩上。背面有一行褪色的字：愿你记得回家的路。"
      },
      {
        "id": "photo_school_gate",
        "name": "校门口的留影",
        "category": "photo",
        "chapter": "memories",
        "pickupPrompt": "拾取「校门口的留影」",
        "viewText": "开学第一天，书包比人还宽。拍照的人故意退后两步，把整座校门和那个小小的身影一起留了下来。"
      },
      {
        "id": "photo_family_dinner",
        "name": "年夜饭",
        "category": "photo",
        "chapter": "memories",
        "pickupPrompt": "拾取「年夜饭」",
        "viewText": "圆桌上摆满了菜，每个人的脸都被闪光灯照得很亮。只有靠窗的那把椅子空着，碗筷却摆得整整齐齐。"
      },
      {
        "id": "photo_old_house",
        "name": "老宅旧影",
        "category": "photo",
        "chapter": "memories",
        "pickupPrompt": "拾取「老宅旧影」",
        "viewText": "照片里的老宅还没有现在这么旧。二楼最右侧的窗户后面，似乎有一个模糊的人影。"
      },
      {
        "id": "book_picture_book",
        "name": "翻旧的连环画",
        "category": "book",
        "chapter": "memories",
        "pickupPrompt": "拾取「翻旧的连环画」",
        "viewText": "书页已经卷边，某一页的角落画着一个歪歪扭扭的小太阳。那是小时候的你留给自己的记号。"
      },
      {
        "id": "book_textbook",
        "name": "写满笔记的课本",
        "category": "book",
        "chapter": "memories",
        "pickupPrompt": "拾取「写满笔记的课本」",
        "viewText": "空白处密密麻麻写着公式和老师的口头禅。最后一页却只有一句话：今天也要早点回家。"
      },
      {
        "id": "book_father_diary",
        "name": "父亲的日记",
        "category": "book",
        "chapter": "memories",
        "pickupPrompt": "拾取「父亲的日记」",
        "viewText": "日记停在一个雨夜。父亲写道，有些东西不该被记起，可越是想封存，门后的声音就越清晰。"
      },
      {
        "id": "book_recipe",
        "name": "手抄菜谱",
        "category": "book",
        "chapter": "memories",
        "pickupPrompt": "拾取「手抄菜谱」",
        "viewText": "熟悉的字迹记着红烧肉要放几颗冰糖。页边有一行小字：等孩子回来再做一次。"
      },
      {
        "id": "paper_drawing",
        "name": "蜡笔画",
        "category": "paper",
        "chapter": "memories",
        "pickupPrompt": "拾取「蜡笔画」",
        "viewText": "画上有三个人、一栋房子和一轮很大的太阳。孩子的笔迹在角落写着：我们永远住在一起。"
      },
      {
        "id": "paper_report_card",
        "name": "成绩单",
        "category": "paper",
        "chapter": "memories",
        "pickupPrompt": "拾取「成绩单」",
        "viewText": "评语栏里写着“聪明，但不够专心”。父亲的签名旁边，留着一个被橡皮擦掉又重新描好的笑脸。"
      },
      {
        "id": "paper_letter_home",
        "name": "未寄出的家书",
        "category": "paper",
        "chapter": "memories",
        "pickupPrompt": "拾取「未寄出的家书」",
        "viewText": "信封没有贴邮票。信里反复写着同一句：等我把手头的事处理完，就回去看看。"
      },
      {
        "id": "paper_movie_ticket",
        "name": "电影票根",
        "category": "paper",
        "chapter": "memories",
        "pickupPrompt": "拾取「电影票根」",
        "viewText": "两张连号的票根，日期已经模糊。背面有人用铅笔写着：下次还要一起来。"
      },
      {
        "id": "clue_music_box",
        "name": "走调的八音盒",
        "category": "memory_clue",
        "chapter": "sealed",
        "audioCue": "clue_music_box",
        "pickupPrompt": "封存「走调的八音盒」",
        "viewText": "八音盒转得很慢，母亲的哼唱从发条声里浮出来，又一点点走调。那曾是你最安心的声音。可旋律停下的地方，为什么会有一声落锁的轻响？"
      },
      {
        "id": "sound_unanswered_phone",
        "name": "无人接听的电话",
        "category": "memory_clue",
        "chapter": "sealed",
        "audioCue": "unanswered_phone",
        "pickupPrompt": "封存「无人接听的电话」",
        "viewText": "分机在墙上响了很久。留言里，母亲一遍遍问：“今天回来吃饭吗？”电话这头的你明明听见了，却始终没有伸手。"
      },
      {
        "id": "sound_rainy_argument",
        "name": "雨夜争吵",
        "category": "memory_clue",
        "chapter": "sealed",
        "audioCue": "rainy_argument",
        "pickupPrompt": "封存「雨夜争吵」",
        "viewText": "雨声、摔碎的瓷碗、父亲的叹息。“这个家迟早被你毁了。”“那就毁干净。”说这句话的声音，和你一模一样。"
      },
      {
        "id": "sound_locked_outside",
        "name": "从外面落下的门锁",
        "category": "memory_clue",
        "chapter": "sealed",
        "audioCue": "locked_from_outside",
        "pickupPrompt": "封存「从外面落下的门锁」",
        "viewText": "门合上了。锁舌是从走廊这一侧落下的，随后门内传来急促的拍门声。你站在门外，手一直没有松开。"
      },
      {
        "id": "sound_scream_cut",
        "name": "被截断的惨叫",
        "category": "memory_clue",
        "chapter": "sealed",
        "audioCue": "scream_cut",
        "pickupPrompt": "封存「被截断的惨叫」",
        "viewText": "一声惨叫只持续了半秒，就被刺耳的电流声吞没。那不是失真。只是有人再也没有发出声音。"
      },
      {
        "id": "sound_glass_break",
        "name": "玻璃碎裂后的闷响",
        "category": "memory_clue",
        "chapter": "sealed",
        "audioCue": "glass_break",
        "pickupPrompt": "封存「玻璃碎裂后的闷响」",
        "viewText": "玻璃碎裂，接着是什么重物倒下的声音。之后很长一段时间，屋里只剩挂钟在走。你数过那些秒。"
      },
      {
        "id": "sound_dragging",
        "name": "走廊里的拖拽声",
        "category": "memory_clue",
        "chapter": "sealed",
        "audioCue": "dragging_sound",
        "pickupPrompt": "封存「走廊里的拖拽声」",
        "viewText": "布料摩擦着水泥地，一步，又一步。那个声音在楼梯口停住，像在确认还有没有人在看。"
      },
      {
        "id": "sound_emergency_dial",
        "name": "没有拨完的求救电话",
        "category": "memory_clue",
        "chapter": "sealed",
        "audioCue": "emergency_dial",
        "pickupPrompt": "封存「没有拨完的求救电话」",
        "viewText": "听筒里响起按键音：1……2……然后被挂断了。忙音里，你听见自己对自己说：再等一会儿，一切就结束了。"
      },
      {
        "id": "sound_reversed_lullaby",
        "name": "倒放的摇篮曲",
        "category": "memory_clue",
        "chapter": "sealed",
        "audioCue": "reversed_lullaby",
        "pickupPrompt": "封存「倒放的摇篮曲」",
        "viewText": "熟悉的摇篮曲倒着播放，母亲的哼唱变成细小的呢喃：“只要他们都不出声，这个家就安静了。”"
      },
      {
        "id": "sound_confession_tape",
        "name": "磁带里的自白",
        "category": "memory_clue",
        "chapter": "sealed",
        "audioCue": "confession_tape",
        "pickupPrompt": "封存「磁带里的自白」",
        "viewText": "磁带里传来你平静的声音：“门是我锁的。灯是我关的。等他们都不再出声，就没人再吵了。”磁带到头，咔的一声，像有什么东西终于松开了。"
      },
      {
        "id": "clue_stopped_clock",
        "name": "停摆的挂钟",
        "category": "memory_clue",
        "chapter": "sealed",
        "audioCue": "stopped_clock",
        "pickupPrompt": "封存「停摆的挂钟」",
        "viewText": "挂钟的指针死死停在凌晨 3 点 17 分。你把时间重新拨到这一刻，齿轮里传来一声轻响——这是那晚所有声音开始的时刻。"
      }
    ]
  },
  "slots": {
    "PROP_Corridor_Photo_3_147": {
      "item": "photo_childhood",
      "room": "走廊",
      "trs": [
        6.55,
        2.227,
        -7.8,
        180.0,
        -0.0,
        180.0,
        1.0,
        1.0,
        1.0
      ]
    },
    "PROP_Corridor_Photo_2_146": {
      "item": "photo_school_gate",
      "room": "走廊",
      "trs": [
        5.85,
        1.5,
        -7.94,
        180.0,
        -5e-06,
        -168.999998,
        1.0,
        1.0,
        1.0
      ]
    },
    "PROP_Corridor_Photo_1_145": {
      "item": "photo_old_house",
      "room": "走廊",
      "trs": [
        5.2,
        1.55,
        -7.94,
        180.0,
        -5e-06,
        180.0,
        1.0,
        1.0,
        1.0
      ]
    },
    "PROP_Living_Photo_A_152": {
      "item": "photo_family_dinner",
      "room": "客厅",
      "trs": [
        3.75,
        0.84,
        -0.3,
        0.0,
        10.000001,
        0.0,
        1.0,
        1.0,
        1.0
      ]
    },
    "PROP_Living_Papers_156": {
      "item": "paper_letter_home",
      "room": "客厅",
      "trs": [
        4.302809,
        0.0055,
        -3.553409,
        0.0,
        -0.0,
        0.0,
        1.0,
        1.0,
        1.0
      ]
    },
    "PROP_Kitchen_Papers_158": {
      "item": "book_recipe",
      "room": "厨房",
      "trs": [
        10.796347,
        0.378,
        -4.343197,
        0.0,
        -0.0,
        0.0,
        1.0,
        1.0,
        1.0
      ]
    },
    "PROP_Bedroom_Photo_A_161": {
      "item": "paper_report_card",
      "room": "卧室",
      "trs": [
        3.55,
        0.88,
        -8.3,
        0.0,
        5.0,
        0.0,
        1.0,
        1.0,
        1.0
      ]
    },
    "PROP_Bedroom_LoosePhotos_164": {
      "item": "paper_movie_ticket",
      "room": "卧室",
      "trs": [
        4.353752,
        0.005,
        -10.695395,
        0.0,
        -0.0,
        0.0,
        1.0,
        1.0,
        1.0
      ]
    },
    "PROP_Bedroom_Papers_165": {
      "item": "book_father_diary",
      "room": "卧室",
      "trs": [
        4.280335,
        0.005,
        -10.942978,
        0.0,
        -0.0,
        0.0,
        1.0,
        1.0,
        1.0
      ]
    },
    "PROP_StairHall_Papers_167": {
      "item": "book_textbook",
      "room": "楼梯厅",
      "trs": [
        15.071783,
        0.005,
        -4.964774,
        0.0,
        -0.0,
        0.0,
        1.0,
        1.0,
        1.0
      ]
    },
    "PROP_Living_Books_Floor_157": {
      "item": "book_picture_book",
      "room": "客厅",
      "trs": [
        0.9,
        0.0,
        -4.6,
        0.0,
        -0.0,
        0.0,
        1.0,
        1.0,
        1.0
      ]
    },
    "BSMT_Prop_Workshop_Toolbox_279": {
      "item": "",
      "room": "地下室",
      "trs": [
        12.4,
        -2.8,
        -12.4,
        0.0,
        25.000001,
        0.0,
        1.0,
        1.0,
        1.0
      ]
    },
    "PROP_Corridor_Papers_148": {
      "item": "paper_drawing",
      "room": "走廊",
      "trs": [
        7.661065,
        0.005,
        -6.939804,
        0.0,
        -0.0,
        0.0,
        1.0,
        1.0,
        1.0
      ]
    }
  },
  "rewards": {
    "sound_rainy_argument": "电闸损坏",
    "clue_music_box": "走调的八音盒",
    "sound_unanswered_phone": "电话持续响起",
    "sound_dragging": "墙上照片发生变化",
    "clue_stopped_clock": "时钟停止转动",
    "sound_glass_break": "家具自行位移",
    "sound_reversed_lullaby": "收音机自动播放",
    "sound_scream_cut": "通风管里的惨叫声",
    "sound_locked_outside": "储藏室门被锁住",
    "sound_emergency_dial": "没有拨完的求救电话",
    "sound_confession_tape": "老式录音机自转"
  }
};

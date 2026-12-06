#!/usr/bin/env python3
from pathlib import Path
from pptx import Presentation
from pptx.util import Inches, Pt
from pptx.dml.color import RGBColor
from pptx.enum.text import PP_ALIGN, MSO_ANCHOR
from pptx.enum.shapes import MSO_SHAPE
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "dist" / "BrightOS-Launch-Event-40-Slides.pptx"
P = ROOT / "previews"
LOGO = ROOT / "src/images/Logo120.png"
AVATAR = ROOT / "src/images/DeveloperAvatar120.png"
REFERENCE = ROOT / "docs/assets/brightos-system-reference.png"

W, H = Inches(13.333), Inches(7.5)
BLACK = RGBColor(17, 17, 17)
WHITE = RGBColor(255, 255, 255)
MIST = RGBColor(245, 246, 247)
GRAY = RGBColor(105, 109, 116)
LINE = RGBColor(205, 208, 211)
BLUE = RGBColor(68, 148, 225)
ORANGE = RGBColor(245, 162, 68)
GREEN = RGBColor(55, 181, 111)
FONT = "PingFang SC"

prs = Presentation()
prs.slide_width, prs.slide_height = W, H
blank = prs.slide_layouts[6]

def rect(slide, x, y, w, h, fill=WHITE, line=BLACK, radius=True, lw=1.3):
    shape = slide.shapes.add_shape(MSO_SHAPE.ROUNDED_RECTANGLE if radius else MSO_SHAPE.RECTANGLE,
                                   Inches(x), Inches(y), Inches(w), Inches(h))
    shape.fill.solid(); shape.fill.fore_color.rgb = fill
    shape.line.color.rgb = line; shape.line.width = Pt(lw)
    shape.adjustments[0] = 0.12 if radius else 0
    return shape

def text(slide, value, x, y, w, h, size=24, bold=False, color=BLACK,
         align=PP_ALIGN.LEFT, font=FONT, valign=MSO_ANCHOR.MIDDLE):
    box = slide.shapes.add_textbox(Inches(x), Inches(y), Inches(w), Inches(h))
    tf = box.text_frame; tf.clear(); tf.word_wrap = True; tf.vertical_anchor = valign
    p = tf.paragraphs[0]; p.alignment = align
    r = p.add_run(); r.text = value
    r.font.name = font; r.font.size = Pt(size); r.font.bold = bold; r.font.color.rgb = color
    return box

def image(slide, path, x, y, w=None, h=None, crop=False):
    path = str(path)
    if w is None and h is None: return slide.shapes.add_picture(path, Inches(x), Inches(y))
    if crop and w and h:
        im = Image.open(path); iw, ih = im.size; target = w / h; source = iw / ih
        pic = slide.shapes.add_picture(path, Inches(x), Inches(y), width=Inches(w), height=Inches(h))
        if source > target:
            visible = target / source; pic.crop_left = pic.crop_right = (1-visible)/2
        else:
            visible = source / target; pic.crop_top = pic.crop_bottom = (1-visible)/2
        return pic
    return slide.shapes.add_picture(path, Inches(x), Inches(y), width=Inches(w) if w else None, height=Inches(h) if h else None)

def base(num, title=None, kicker=None, dark=False):
    s = prs.slides.add_slide(blank)
    bg = s.background.fill; bg.solid(); bg.fore_color.rgb = BLACK if dark else MIST
    if title:
        if kicker: text(s, kicker.upper(), .65, .35, 5.5, .35, 10, True, ORANGE if dark else GRAY)
        text(s, title, .65, .68, 11.8, .7, 28, True, WHITE if dark else BLACK)
    text(s, f"{num:02d}", 12.15, 7.08, .55, .22, 9, False, RGBColor(150,150,150), PP_ALIGN.RIGHT)
    return s

def title_slide(num, title, subtitle="", dark=False):
    s = base(num, dark=dark)
    text(s, title, .8, 2.25, 11.7, 1.15, 48, True, WHITE if dark else BLACK, PP_ALIGN.CENTER)
    if subtitle: text(s, subtitle, 1.6, 3.48, 10.1, .55, 18, False, RGBColor(205,205,205) if dark else GRAY, PP_ALIGN.CENTER)
    return s

def bullets(slide, items, x, y, w, size=20, color=BLACK, gap=.62):
    for i, item in enumerate(items):
        text(slide, "●", x, y+i*gap, .3, .38, 10, True, ORANGE)
        text(slide, item, x+.35, y+i*gap-.02, w-.35, .48, size, False, color)

def phone(slide, path, x, y, h=5.55):
    im = Image.open(path); ratio = im.width/im.height; w = h*ratio
    image(slide, path, x, y, w=w, h=h)
    return w

def metric(slide, value, label, x, y, w=2.55, accent=BLUE):
    rect(slide, x, y, w, 1.35, WHITE, BLACK)
    text(slide, value, x+.18, y+.12, w-.36, .62, 29, True, accent)
    text(slide, label, x+.18, y+.76, w-.36, .35, 12, False, GRAY)

# 01
s=base(1, dark=True); image(s, LOGO, 6.05, .7, 1.2, 1.2); text(s,"BrightOS",1,2.15,11.33,1.05,54,True,WHITE,PP_ALIGN.CENTER); text(s,"让阅读设备成为真正的个人系统",2,3.3,9.33,.55,21,False,RGBColor(210,210,210),PP_ALIGN.CENTER); text(s,"BrightWeb eBook · 小纸 Pico",3.4,5.75,6.5,.45,16,True,ORANGE,PP_ALIGN.CENTER)
# 02
s=title_slide(2,"今天，我们重新定义小屏阅读","BrightOS 1.0 Developer Beta",True); text(s,"READ  ·  ORGANIZE  ·  THINK",3.4,5.35,6.5,.45,15,True,ORANGE,PP_ALIGN.CENTER)
# 03
s=base(3,"为什么是现在","从阅读器到个人信息终端"); bullets(s,["电子纸设备足够轻、足够专注，却长期停留在单一阅读场景","学习、阅读与轻量工具被分散在手机、纸张和多个应用之间","我们需要一个低干扰、长续航、随身可用的系统入口"],.85,1.8,6.1,20); image(s,REFERENCE,7.2,1.65,5.5,2.75); metric(s,"4.7\"","电子纸显示",7.25,4.75); metric(s,"ESP32-S3","系统核心",10.05,4.75,2.65,ORANGE)
# 04
s=base(4,"我们看到的三个问题","PROBLEM");
for i,(n,t,d) in enumerate([("01","功能割裂","阅读、课表、备忘录各自为政"),("02","注意力过载","手机通知不断打断深度阅读"),("03","设备封闭","固件更新与内容导入门槛高")]):
    x=.75+i*4.15; rect(s,x,1.75,3.7,4.4,WHITE,BLACK); text(s,n,x+.25,2.0,1,.45,24,True,ORANGE); text(s,t,x+.25,2.75,3.15,.55,25,True); text(s,d,x+.25,3.65,3.15,1.1,17,False,GRAY)
# 05
s=title_slide(5,"BrightOS 的答案","一个为阅读、学习与思考而生的轻量系统",False); image(s,LOGO,6.07,4.35,1.15,1.15)
# 06
s=base(6,"产品哲学","READ · SYNC · FOCUS");
for i,(a,b,c) in enumerate([("READ","回到文字本身","清晰排版、连续阅读、实体按键翻页"),("SYNC","让内容自然流动","Wi-Fi 传输、SD 卡、在线 OTA"),("FOCUS","只保留真正重要的","低干扰界面、课前提醒、离线可用")]):
 x=.75+i*4.15; text(s,a,x,1.8,3.7,.7,31,True,[BLUE,GREEN,ORANGE][i]); text(s,b,x,2.7,3.7,.5,20,True); text(s,c,x,3.45,3.6,1.35,16,False,GRAY)
# 07
s=base(7,"BrightWeb eBook","硬件与系统，为彼此而设计"); phone(s,P/'05-about.png',.8,1.45,5.65); bullets(s,["ESP32-S3 硬件平台","4.7 英寸电子纸显示屏","microSD 扩展与容量状态显示","底部实体按键与触控协同","USB-C 连接与 Wi-Fi 网络"],6.15,1.75,5.8,19)
# 08
s=base(8,"开机，直接进入桌面","像手机一样自然，但更安静"); phone(s,P/'03-apps.png',.9,1.45,5.7); text(s,"应用即入口",6.3,1.75,5.5,.65,32,True); bullets(s,["默认进入应用桌面","图标与名称一目了然","主页键随时回到桌面","三页应用布局，状态保持一致"],6.3,2.65,5.7,19)
# 09
s=base(9,"统一的系统语言","白色界面，黑色描边"); phone(s,P/'04-settings.png',.8,1.45,5.65); rect(s,6.2,1.75,5.85,3.7,WHITE,BLACK); text(s,"克制，不等于简陋",6.55,2.05,5.15,.55,28,True); bullets(s,["高对比度，适配电子纸显示","大圆角用于关键容器与图标","动态时间贯穿所有页面","排版为 4.7 英寸屏幕重新优化"],6.55,2.95,5.1,18)
# 10
s=base(10,"阅读，是系统的第一原则","READER"); phone(s,P/'02-reader.png',.75,1.45,5.7); text(s,"没有多余动画，只有清晰文字",6.15,1.8,6,.8,30,True); bullets(s,["EPUB / TXT / XTC 阅读","阅读进度与页码状态","实体按键快速翻页","字号、行距、边距与方向设置","睡眠后快速回到阅读现场"],6.2,2.85,5.8,18)
# 11
s=base(11,"书库，不是首页","内容以书为中心"); phone(s,P/'01-home.png',.8,1.45,5.7); bullets(s,["书名完整呈现","作者与进度快速扫描","最近阅读直接续读","书库与桌面职责分离"],6.2,1.95,5.8,20); text(s,"主页键回桌面，书库只负责书。",6.2,5.25,5.4,.6,22,True,ORANGE)
# 12
s=base(12,"应用桌面","第一屏：高频核心应用"); phone(s,P/'03-apps.png',.85,1.45,5.7); text(s,"文件 · 书库 · Bright AI\n设置 · 文件传输 · 备忘录\nAI Page · 阅读统计 · 计算器",6.15,1.85,5.8,2.2,24,True); text(s,"每一个图标都配套独立 Logo。",6.15,4.65,5.5,.5,18,False,GRAY)
# 13
s=base(13,"应用桌面","第二屏：阅读与记录"); phone(s,P/'03b-apps-page-2.png',.85,1.45,5.7); bullets(s,["图库：管理本地图片","备忘录：快速记录想法","时钟：查看时间与日期"],6.2,2.05,5.6,22)
# 14
s=base(14,"应用桌面","第三屏：时间工具"); phone(s,P/'03d-apps-page-3.png',.85,1.45,5.7); bullets(s,["翻页日历：与锁屏视觉一致","日程提醒：结合课表使用","轻量工具保持离线可用"],6.2,2.05,5.6,22)
# 15
s=base(15,"课程表","导入一次，按时提醒"); phone(s,P/'06a-timetable.png',.8,1.45,5.65); bullets(s,["支持从 SD 卡导入自定义课表","课程名称完整显示，例如“地理”而不是“地”","不显示课程地点，减少无效信息","上课时间自动提醒"],6.15,1.8,5.9,19)
# 16
s=base(16,"上课提醒","在正确的时间，只提醒正确的事"); phone(s,P/'06-timetable-reminder.png',.8,1.45,5.65); text(s,"08:00",6.25,1.75,4,.85,42,True,BLUE); text(s,"地理",6.25,2.65,4,.75,34,True); text(s,"08:00 - 08:45",6.25,3.45,4,.45,18,False,GRAY); bullets(s,["全屏高对比提醒","实体键快速确认","课程地点默认隐藏"],6.25,4.25,5.5,18)
# 17
s=base(17,"Bright AI","AI 成为独立应用"); phone(s,P/'07-ai-input.png',.8,1.45,5.65); bullets(s,["独立应用入口","长按底部圆形键快速唤起","清晰输入框与开始按钮","适合问答、摘要与学习辅助"],6.15,1.9,5.8,20)
# 18
s=base(18,"有网时，连接智能","ONLINE"); phone(s,P/'07-ai-online.png',.85,1.45,5.7); text(s,"Siri Orb 风格的唤起状态",6.25,1.75,5.6,.65,29,True); bullets(s,["视觉反馈明确","保持电子纸可读性","提示当前 AI 连接状态"],6.25,2.85,5.4,19)
# 19
s=base(19,"没有麦克风，也可以自然输入","KEYBOARD"); phone(s,P/'08-ai-keyboard.png',.8,1.45,5.65); bullets(s,["屏幕键盘直接输入","输入框始终可见","实体按键辅助确认","适配无麦克风硬件"],6.15,1.9,5.7,20)
# 20
s=base(20,"离线时，明确告知","OFFLINE"); phone(s,P/'09-ai-offline.png',.8,1.45,5.65); text(s,"未连接网络",6.2,2.0,5.7,.75,34,True); text(s,"连接 Wi-Fi 后即可使用 Bright AI。",6.2,2.85,5.7,.5,19,False,GRAY); rect(s,6.2,4.1,4.2,.7,WHITE,BLACK); text(s,"前往网络设置",6.2,4.1,4.2,.7,18,True,BLACK,PP_ALIGN.CENTER)
# 21
s=base(21,"备忘录","把稍纵即逝的想法留下来"); phone(s,P/'03e-memo.png',.8,1.45,5.65); bullets(s,["纯文本记录","适合课堂、阅读摘记与待办","内容保存在本地","电子纸长时间查看更舒适"],6.15,1.95,5.75,20)
# 22
s=base(22,"图库","阅读之外，也能看见"); phone(s,P/'03c-gallery.png',.8,1.45,5.65); bullets(s,["浏览 SD 卡图片","支持屏保与自定义封面素材","文件类型与目录清晰显示","为电子纸优化灰阶呈现"],6.15,1.95,5.75,20)
# 23
s=base(23,"翻页日历","时间，也可以有纸张感"); phone(s,P/'03g-flip-calendar.png',.8,1.45,5.65); bullets(s,["大字号日期","农历与星期信息","可作为独立 App 手动进入","与锁屏日历保持统一视觉"],6.15,1.95,5.75,20)
# 24
s=base(24,"时钟","所有页面，都有动态时间"); phone(s,P/'03f-clock.png',.8,1.45,5.65); text(s,"15:32",6.25,1.85,5,.9,46,True); bullets(s,["系统时间统一更新","日期与农历信息","左右键切换表盘","适合桌面常驻查看"],6.25,3.0,5.5,19)
# 25
s=base(25,"计算器","离线、直接、够用"); phone(s,P/'03h-calculator.png',.8,1.45,5.65); text(s,"1,234 + 567 = 1,801",6.2,1.85,5.8,.7,29,True); bullets(s,["基础四则运算","大按键布局","结果高对比显示","已加入应用桌面与系统预览"],6.2,2.95,5.7,19)
# 26
s=base(26,"存储空间","SD 卡状态一眼可见"); phone(s,P/'06b-storage.png',.8,1.45,5.65); bullets(s,["插入后显示已用容量 / 总容量","未插入时显示“未接入 SD”","书籍、图片、课表统一存储","支持 microSD 扩展"],6.15,1.95,5.75,20)
# 27
s=base(27,"锁屏与屏保","关屏之后，仍然属于你"); image(s,REFERENCE,.65,1.55,6.1,3.05); bullets(s,["自定义屏保图片","当前书籍封面","翻页日历锁屏","空白与高对比模式"],7.1,1.8,5.1,20); text(s,"电子纸静态显示，信息无需持续点亮。",7.1,5.0,5.1,.6,19,True,ORANGE)
# 28
s=base(28,"实体按键","让操作形成肌肉记忆");
for i,(key,desc) in enumerate([("返回键","返回上一层"),("圆形主页键","短按回桌面，长按 Bright AI"),("翻页键","列表移动与阅读翻页")]):
 y=1.7+i*1.45; rect(s,.9,y,11.2,1.0,WHITE,BLACK); text(s,key,1.25,y+.18,3.4,.55,22,True); text(s,desc,4.65,y+.18,6.9,.55,19,False,GRAY)
# 29
s=base(29,"关于本机","系统信息应该在设置里"); phone(s,P/'05-about.png',.8,1.45,5.65); bullets(s,["设备型号：BrightWeb eBook","芯片：ESP32-S3","版本：BrightOS 1.0 Developer Beta","SD 卡容量状态","开发者与联合视觉设计信息"],6.15,1.75,5.8,18)
# 30
s=base(30,"系统更新","OTA，不再是开发者专属"); text(s,"update.brightweb.top",.8,1.65,11.7,.75,36,True,BLUE,PP_ALIGN.CENTER); bullets(s,["设备端 Wi-Fi OTA 检查更新","浏览器在线一键刷机","完整固件与应用固件分离发布","SHA-256 与 MD5 双重校验","无需 Docker 的轻量服务器部署"],3.0,2.75,7.5,19)
# 31
s=base(31,"在线一键刷机","连接 USB，选择串口，开始写入");
for i,(n,t) in enumerate([("1","连接 BrightWeb eBook"),("2","进入下载模式"),("3","浏览器选择串口"),("4","等待写入完成")]):
 x=.7+i*3.15; rect(s,x,2.05,2.75,2.5,WHITE,BLACK); text(s,n,x+.2,2.25,.7,.7,32,True,ORANGE); text(s,t,x+.25,3.15,2.25,.9,18,True)
text(s,"桌面版 Chrome / Edge",4.2,5.25,4.9,.45,16,False,GRAY,PP_ALIGN.CENTER)
# 32
s=base(32,"可靠性设计","让更新可验证、可恢复");
for i,(t,d) in enumerate([("固件标识","Read Pico 板级标记校验"),("完整镜像","从 0x0000 写入，适合首次安装"),("OTA 镜像","仅更新应用分区"),("服务监控","systemd 托管，Caddy 自动 HTTPS")]):
 x=.8+(i%2)*6.15; y=1.65+(i//2)*2.1; rect(s,x,y,5.65,1.6,WHITE,BLACK); text(s,t,x+.25,y+.2,5.1,.45,21,True); text(s,d,x+.25,y+.78,5.1,.45,16,False,GRAY)
# 33
s=base(33,"不是更多功能，而是更好的组合","PRODUCTIVITY"); text(s,"阅读",1.0,2.0,2.1,.7,34,True,BLUE,PP_ALIGN.CENTER); text(s,"+",3.1,2.0,.7,.7,34,True,GRAY,PP_ALIGN.CENTER); text(s,"学习",3.8,2.0,2.1,.7,34,True,GREEN,PP_ALIGN.CENTER); text(s,"+",5.9,2.0,.7,.7,34,True,GRAY,PP_ALIGN.CENTER); text(s,"记录",6.6,2.0,2.1,.7,34,True,ORANGE,PP_ALIGN.CENTER); text(s,"+",8.7,2.0,.7,.7,34,True,GRAY,PP_ALIGN.CENTER); text(s,"AI",9.4,2.0,2.1,.7,34,True,BLACK,PP_ALIGN.CENTER); text(s,"= BrightOS",3.6,3.55,6.1,1,44,True,BLACK,PP_ALIGN.CENTER); text(s,"一台低干扰的个人学习终端",3.3,4.72,6.7,.5,20,False,GRAY,PP_ALIGN.CENTER)
# 34
s=base(34,"为谁而来","USERS");
for i,(t,d) in enumerate([("学生","课表提醒、阅读、备忘录与计算器"),("深度阅读者","低干扰阅读、书库与进度同步"),("开发者与极客","开放刷机、OTA 与可扩展固件")]):
 x=.75+i*4.15; rect(s,x,1.8,3.7,3.8,WHITE,BLACK); text(s,t,x+.25,2.15,3.2,.55,27,True,[BLUE,GREEN,ORANGE][i]); text(s,d,x+.25,3.05,3.15,1.4,17,False,GRAY)
# 35
s=base(35,"版本与服务","一个版本，持续更新"); rect(s,1.0,1.65,11.3,3.9,WHITE,BLACK); text(s,"BrightOS 1.0 Developer Beta",1.45,2.05,10.4,.65,33,True); bullets(s,["BrightWeb eBook / 小纸 Pico 固件","完整系统应用与后续 OTA 更新","在线一键刷机服务","公开发布说明与固件校验信息"],1.45,3.0,9.8,18)
# 36 pricing
s=base(36,"定价","让专注型设备真正可拥有"); text(s,"¥499",.85,1.55,11.65,1.3,62,True,BLACK,PP_ALIGN.CENTER); text(s,"首发价 · 建议零售价",3.4,2.85,6.55,.5,18,False,GRAY,PP_ALIGN.CENTER); rect(s,2.05,3.75,9.25,1.45,WHITE,BLACK); text(s,"BrightWeb eBook 设备 + BrightOS 1.0 Developer Beta",2.35,3.98,8.65,.45,21,True,BLACK,PP_ALIGN.CENTER); text(s,"教育合作与批量采购：联系 BrightWeb Dev Team",3.0,5.65,7.35,.42,15,False,GRAY,PP_ALIGN.CENTER)
# 37
s=base(37,"首发权益","LAUNCH BENEFITS");
for i,(t,d) in enumerate([("系统预装","开机即进入 BrightOS 桌面"),("持续 OTA","Developer Beta 周期内持续更新"),("在线刷机","完整固件随时恢复"),("开发者支持","问题反馈与版本说明")]):
 x=.75+(i%2)*6.2; y=1.65+(i//2)*2.1; rect(s,x,y,5.7,1.55,WHITE,BLACK); text(s,t,x+.25,y+.2,5.1,.45,21,True); text(s,d,x+.25,y+.78,5.1,.42,16,False,GRAY)
# 38
s=base(38,"接下来的路线图","ROADMAP");
for i,(q,t,d) in enumerate([("NOW","1.0 Developer Beta","桌面、阅读、课表、工具、AI、OTA"),("NEXT","体验优化","刷新策略、输入体验、更多文件格式"),("FUTURE","生态扩展","插件接口、同步服务与内容生态")]):
 x=.75+i*4.15; rect(s,x,1.75,3.7,4.0,WHITE,BLACK); text(s,q,x+.25,2.0,3.15,.35,11,True,[BLUE,GREEN,ORANGE][i]); text(s,t,x+.25,2.65,3.15,.55,24,True); text(s,d,x+.25,3.55,3.15,1.25,16,False,GRAY)
# 39
s=base(39,"由我们共同完成","TEAM"); image(s,AVATAR,3.05,1.7,1.35,1.35); image(s,LOGO,8.0,1.7,1.35,1.35); text(s,"大猫Leopard",2.15,3.25,3.2,.5,22,True,BLACK,PP_ALIGN.CENTER); text(s,"开发者",2.15,3.75,3.2,.35,14,False,GRAY,PP_ALIGN.CENTER); text(s,"Bright",7.05,3.25,3.2,.5,22,True,BLACK,PP_ALIGN.CENTER); text(s,"联合视觉设计",7.05,3.75,3.2,.35,14,False,GRAY,PP_ALIGN.CENTER); text(s,"Powered by BrightWeb Dev Team",3.55,5.35,6.25,.5,20,True,ORANGE,PP_ALIGN.CENTER)
# 40
s=base(40,dark=True); image(s,LOGO,6.05,.85,1.2,1.2); text(s,"BrightOS",1,2.25,11.33,.9,50,True,WHITE,PP_ALIGN.CENTER); text(s,"现在，重新开始阅读。",2.5,3.35,8.33,.6,24,False,RGBColor(215,215,215),PP_ALIGN.CENTER); text(s,"首发价 ¥499",3.9,4.55,5.55,.75,31,True,ORANGE,PP_ALIGN.CENTER); text(s,"update.brightweb.top",4.2,5.75,4.95,.4,16,False,WHITE,PP_ALIGN.CENTER)

assert len(prs.slides) == 40
OUT.parent.mkdir(parents=True, exist_ok=True)
prs.save(OUT)
print(OUT)

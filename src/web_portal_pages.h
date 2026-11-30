/*
 * 配网/控制网页 —— 公共片段
 *
 * 版式取自参考仓库 ats-mini-cn-net 的 PageCommon.h（768px 内容列、表格布局、
 * 手机窄屏自适应），按本工程精简。只放静态片段与纯字符串工具，不放路由。
 */
#ifndef WEB_PORTAL_PAGES_H
#define WEB_PORTAL_PAGES_H

#include <Arduino.h>
#include <WiFi.h>

// 页面头（含样式）。样式要点：
//   * box-sizing 保证输入框 padding 不把内容顶出手机屏幕边框；
//   * 正文/表格限制在 768px 内容列，宽窗口不拉满；
//   * long word / URL 用 overflow-wrap 断行，不撑宽页面；
//   * INPUT/TEXTAREA/SELECT 宽度跟容器。
static const char PAGE_HEAD[] PROGMEM = R"HTML(<!DOCTYPE HTML>
<HTML>
<HEAD>
<META CHARSET="UTF-8">
<META NAME="viewport" CONTENT="width=device-width, initial-scale=1.0">
<TITLE>ESP32 网络收音机</TITLE>
<STYLE>
  *, *::before, *::after { box-sizing: border-box; }
  HTML, BODY { margin: 0; padding: 0; width: 100%; max-width: 100%; }
  BODY { padding: 0 8px 8px; font-family: sans-serif; overflow-wrap: anywhere; }
  H1 { text-align: center; font-size: 1.4em; }
  /* 所有直接子元素统一限制在 768px 内容列并左右居中：宽窗口不拉满、
     窄窗口不超屏（"超纲/超边框"的根因就是没统一内容列）。 */
  BODY > H1, BODY > P, BODY > SMALL, BODY > FORM, BODY > FOOTER {
    max-width: 768px; width: 100%; margin-left: auto; margin-right: auto;
    padding-left: 0.6em; padding-right: 0.6em;
  }
  BODY > SMALL { display: block; color: #555; text-align: center; }
  BODY > P { margin-top: 0.8em; margin-bottom: 0.8em; text-align: center; }
  TABLE { width: 100%; max-width: 768px; border: 0; border-collapse: collapse; margin: 0 auto; }
  /* 上下垂直居中、左右也居中；长文本靠断行解决，不靠撑宽表格 */
  TH, TD {
    padding: 0.5em; word-break: break-word; overflow-wrap: anywhere;
    text-align: center; vertical-align: middle;
  }
  TH.heading { background-color: #80A0FF; text-align: center; }
  TD.k { text-align: center; width: 34%; color: #555; font-weight: bold; }
  TD { border-bottom: 1px solid #ddd; }
  INPUT[type=text], INPUT[type=password], INPUT[type=number], SELECT {
    width: 100%; max-width: 100%; padding: 0.5em;
  }
  TEXTAREA { width: 100%; max-width: 768px; display: block; margin: 0.4em auto; padding: 0.5em; font-family: monospace; }
  INPUT[type=file] { max-width: 100%; }
  INPUT[type=submit], INPUT[type=button], BUTTON { max-width: 100%; padding: 0.5em 1.2em; }
  DIV.btn { text-align: center; margin: 1em 0; }
  CODE { white-space: pre-wrap; word-break: break-all; }
  .center { text-align: center; }
  SMALL.count { display: block; text-align: center; color: #555; margin: 0.4em auto; }
  FOOTER.center { color: #888; font-size: 0.75em; margin: 1.5em auto; text-align: center; }
  p.nav { text-align: center; margin: 1em 0; }
  p.nav a { color: #1fa3ec; text-decoration: none; padding: 0 0.4em; }
</STYLE>
</HEAD>
<BODY>
)HTML";

static const char PAGE_FOOT[] PROGMEM = R"HTML(<FOOTER class="center">
内部堆内存：已用 {{heap_used}} KiB / 空闲 {{heap_free}} KiB（页面生成时）
</FOOTER>
</BODY>
</HTML>
)HTML";

// 顶部文字导航（当前页高亮为纯文字，其余为链接；Wi-Fi 页沿用 WiFiManager）
static inline String navHtml(const char *activePath) {
  static const struct { const char *name; const char *path; } pages[] = {
      {"状态", "/"},
      {"网络播放", "/netradio"},
      {"电台", "/stations"},
      {"音频", "/audio"},
      {"编码器", "/encoder"},
      {"设置", "/config"},
      {"备份", "/backup"},
      {"日志", "/log"},
      {"Wi-Fi", "/wifi"},
  };
  String out = F("<p class='nav'>");
  for (size_t i = 0; i < sizeof(pages) / sizeof(pages[0]); i++) {
    if (i) out += F(" | ");
    if (!strcmp(activePath, pages[i].path)) {
      out += pages[i].name;
    } else {
      out += F("<a href='");
      out += pages[i].path;
      out += F("'>");
      out += pages[i].name;
      out += F("</a>");
    }
  }
  out += F("</p>");
  return out;
}

// ---------- 网络播放页表单（版式/分节/JS 模仿参考仓库 ats-mini-cn-net 的 PageNetRadio.h）----------
// 12 个分节与参考仓库一一对应：播放列表 / 收藏 / 蜻蜓FM / 播客 / 音频接线 /
// 音量 / 亮度 / 主题 / 播放顺序 / 熄屏休眠 / 网络共享 / 保存。
// 本固件能落地的字段：playlist（Stations）、bclk/lrc/dout（I2S 引脚）、volume（音量）。
// 其余保留界面框并在说明里注明「本固件暂不支持」，保存时忽略并在结果页列出。
// 占位符 {{xxx}} 由 handleNetRadioGet() 用 String::replace 填入。
static const char PAGE_NETRADIO_FORM[] PROGMEM = R"HTML(<h1>网络播放</h1>
<small>本页版式与分节模仿 ATS-Mini 参考项目的「网络播放」页。本固件可保存的是：<b>播放列表、I2S 接线、网络音量</b>；其余分节（收藏 / 蜻蜓FM / 播客 / 亮度 / 主题 / 循环 / 定时 / 网络共享）保留界面框，<b>本固件暂不支持，填入内容不会保存</b>。</small>
<form action='/netradio' method='POST'>
  <table>
    <tr><th class='heading' colspan='2'>网络收音机播放列表</th></tr>
    <tr><td colspan='2'>
      <small><b>格式</b>：每行一台 <code>名称,URL</code>（英文逗号）；<code>#</code> 开头为注释。
      URL 支持 mp3/aac 直链与 .m3u8（HLS）。<b>本固件列表为平铺</b>：<code>[分组名]</code> 行会原样保留作注释、播放时不分组，
      点播按保存下来的顺序进行。<b>最多 200 台</b>，超限网页会提示且不会保存。</small>
    </td></tr>
    <tr><td class='k'>添加分组</td><td>
      <input type='text' id='grp-name' placeholder='分组名称，例如 新闻'><br>
      <textarea id='grp-links' rows='3' placeholder='每行一个电台：名称,URL；只写 URL 时用分组名当电台名'></textarea><br>
      <input type='button' value='+ 添加分组' onclick='addStationGroup()'>
      <small>&nbsp;插入到下面播放列表末尾（分组行本固件作注释保留）。</small>
    </td></tr>
    <tr><td class='k'>播放列表</td><td>
      <textarea name='playlist' rows='14'>{{playlist}}</textarea><br>
      <small class='count' id='playlist-count'></small>
    </td></tr>

    <tr><th class='heading' colspan='2'>我的收藏</th></tr>
    <tr><td colspan='2'>
      <small><b>本固件暂不支持</b>：参考项目在设备上播放时按住旋钮 1.5 秒可收藏当前电台/曲目，存成 <code>名称,路径</code>。
      本固件没有这套收藏动作，下面的框仅用于展示版式，<b>填写内容不会保存</b>。</small>
    </td></tr>
    <tr><td class='k'>收藏列表</td><td>
      <textarea name='favs' rows='10' placeholder='本固件暂不支持，填写不会保存' disabled></textarea>
    </td></tr>

    <tr><th class='heading' colspan='2'>蜻蜓FM（独立分类）</th></tr>
    <tr><td colspan='2'>
      <small><b>本固件暂不支持</b>：参考项目把蜻蜓直播流单列一份列表（<code>[组]</code> + <code>名称,URL</code>），
      可从服务器整表下载。本固件只有一份通用电台列表——蜻蜓流可直接在上面「播放列表」里按 <code>名称,http://lhttp.qingting.fm/live/&lt;id&gt;/64k.mp3</code> 填写。下面的框仅展示版式，<b>填写不会保存</b>。</small>
    </td></tr>
    <tr><td class='k'>电台列表</td><td>
      <textarea name='qtfmtabs' rows='10' placeholder='本固件暂不支持，填写不会保存' disabled></textarea>
    </td></tr>

    <tr><th class='heading' colspan='2'>播客</th></tr>
    <tr><td colspan='2'>
      <small><b>本固件暂不支持</b>：参考项目用 RSS 2.0 订阅（<code>组名,URL</code>，最多 99 个）并拉取剧集列表。
      本固件没有 RSS 解析，下面的框与「添加分组」按钮仅展示版式，<b>填写不会保存</b>。</small>
    </td></tr>
    <tr><td class='k'>添加分组</td><td>
      <input type='text' id='pod-name' placeholder='分组名称，例如 科技' disabled><br>
      <input type='text' id='pod-url' placeholder='RSS 地址，http:// 或 https://' disabled><br>
      <input type='button' value='+ 添加分组' onclick='addPodcastFeed()' disabled>
    </td></tr>
    <tr><td class='k'>订阅列表</td><td>
      <textarea name='podfeeds' rows='6' placeholder='本固件暂不支持，填写不会保存' disabled></textarea><br>
      <small class='count' id='pod-count'></small>
    </td></tr>

    <tr><th class='heading' colspan='2'>音频输出接线</th></tr>
    <tr><td class='k'>I2S 引脚</td><td>
      <small>三根信号线接 MAX98357。若显示播放中却无声，多半是三根线顺序接反——对照实物改 GPIO 号，保存后自动重启生效。
      务必接好 <b>VCC → 3V3</b>、<b>GND → GND（共地）</b>；OUT- 绝不接 GND；SD/GAIN 悬空。</small><br>
      BCLK=GPIO <input type='number' name='bclk' min='0' max='33' size='2' value='{{bclk}}'>
      &nbsp;LRC=GPIO <input type='number' name='lrc' min='0' max='33' size='2' value='{{lrc}}'>
      &nbsp;DIN=GPIO <input type='number' name='din' min='0' max='33' size='2' value='{{din}}'>
      <small><br>可用 GPIO：4/12/15/18/19/20/21/22/23/25/26/27/32/33；三根线须互不相同。</small>
    </td></tr>
    <tr><td class='k'>音频输出板型</td><td>
      <select name='netboard' disabled>
        <option selected>MAX98357（本固件固定）</option>
        <option>PCM5102+NS4160（本固件暂不支持）</option>
      </select>
      <small><br>本固件只支持 MAX98357 三根线直推，与「音频」页的 6 组预设是同一份配置。</small>
    </td></tr>

    <tr><th class='heading' colspan='2'>网络播放音量</th></tr>
    <tr><td class='k'>音量</td><td>
      <input type='number' name='volume' min='0' max='100' step='1' size='3' value='{{volume}}'> / 100
      <small><br>与设置页、编码器旋钮是同一个音量；保存后立即生效并记忆。软件音量封顶 60%（配合分压防破音）。</small>
    </td></tr>
    <tr><td class='k'>屏幕亮度</td><td>
      <input type='number' name='brightness' min='0' max='255' step='5' size='4' value='0' disabled>
      <small><br><b>本固件暂不支持</b>（OLED 亮度固定），填写不会保存。</small>
    </td></tr>
    <tr><td class='k'>界面主题</td><td>
      <select disabled><option>本固件暂不支持（OLED 单色）</option></select>
    </td></tr>

    <tr><th class='heading' colspan='2'>播放顺序</th></tr>
    <tr><td class='k'>文件播放循环</td><td>
      <select disabled><option>本固件暂不支持（按列表顺序循环）</option></select>
    </td></tr>

    <tr><th class='heading' colspan='2'>熄屏与休眠定时</th></tr>
    <tr><td class='k'>熄屏</td><td>
      <input type='number' min='0' max='90' step='5' size='3' value='0' disabled> 秒
      <small>&nbsp;<b>本固件暂不支持</b>，填写不会保存。</small>
    </td></tr>
    <tr><td class='k'>休眠</td><td>
      <input type='number' min='0' max='300' step='1' size='3' value='0' disabled> 分钟
      <small>&nbsp;<b>本固件暂不支持</b>，填写不会保存。</small>
    </td></tr>

    <tr><th class='heading' colspan='2'>网络共享（Samba / WebDAV / Subsonic）</th></tr>
    <tr><td colspan='2'>
      <small><b>本固件暂不支持</b>：参考项目用一段文本框按 <code># ---- 协议 ----</code> 分节填写
      Samba / WebDAV / Subsonic 连接（每行 <code>名称,字段|字段…</code>，每类最多 9 条）。
      本固件没有 SMB/WebDAV/Subsonic 客户端，下面的框仅展示版式，<b>填写不会保存</b>。</small><br>
      <textarea name='netconn' rows='10' placeholder='本固件暂不支持，填写不会保存' disabled></textarea>
    </td></tr>

    <tr><th class='heading' colspan='2'><input type='submit' value='保存'></th></tr>
  </table>
</form>
<script>
function addStationGroup(){
  var nameEl = document.getElementById('grp-name');
  var linkEl = document.getElementById('grp-links');
  var t = document.querySelector('TEXTAREA[name=playlist]');
  if(!nameEl || !linkEl || !t) return;
  var name = nameEl.value.replace(/[\[\]\r\n]/g, '');
  name = name.replace(/^\s+|\s+$/g, '');
  if(!name){ window.alert('请先填分组名称。'); nameEl.focus(); return; }
  var lines = linkEl.value.split(/\r?\n/), out = [];
  for(var i = 0; i < lines.length; i++){
    var s = lines[i].replace(/^\s+|\s+$/g, '');
    if(!s) continue;
    if(s.indexOf(',') < 0) s = name + ',' + s;
    out.push(s);
  }
  if(!out.length){ window.alert('请至少填一个电台链接。'); linkEl.focus(); return; }
  insertAtCursor(t, '\n[' + name + ']\n' + out.join('\n') + '\n');
  nameEl.value = ''; linkEl.value = ''; updateStationCount();
}
function addPodcastFeed(){
  var nameEl = document.getElementById('pod-name');
  var urlEl = document.getElementById('pod-url');
  var t = document.querySelector('TEXTAREA[name=podfeeds]');
  if(!nameEl || !urlEl || !t) return;
  var name = nameEl.value.replace(/[,\r\n]/g, '').replace(/^\s+|\s+$/g, '');
  var url = urlEl.value.replace(/[\r\n]/g, '').replace(/^\s+|\s+$/g, '');
  if(!name){ window.alert('请先填分组名称。'); nameEl.focus(); return; }
  if(url.indexOf('http://') !== 0 && url.indexOf('https://') !== 0){
    window.alert('RSS 地址必须以 http:// 或 https:// 开头。'); urlEl.focus(); return;
  }
  insertAtCursor(t, '\n' + name + ',' + url + '\n');
  nameEl.value = ''; urlEl.value = ''; updatePodCount();
}
function insertAtCursor(t, text){
  var s = t.selectionStart, e = t.selectionEnd;
  if(typeof s !== 'number'){ t.value += text; return; }
  t.value = t.value.slice(0, s) + text + t.value.slice(e);
  t.selectionStart = t.selectionEnd = s + text.length;
  t.focus();
}
// 本固件上限 200 台（参考项目 1000 台），分组行只作注释、不参与分组播放。
function analyzeStations(text){
  var lines = text.split(/\r?\n/), total = 0;
  for(var i = 0; i < lines.length; i++){
    var s = lines[i].replace(/^\s+|\s+$/g, '');
    if(!s || s.charAt(0) === '#') continue;
    if(s.charAt(0) === '[' && s.charAt(s.length - 1) === ']') continue;
    if(s.indexOf(',') < 0) continue;
    total++;
  }
  return { total: total };
}
function updateStationCount(){
  var t = document.querySelector('TEXTAREA[name=playlist]');
  var el = document.getElementById('playlist-count');
  if(!t || !el) return;
  var n = analyzeStations(t.value).total;
  el.textContent = '当前 ' + n + ' 台 / 最多 200 台' + (n > 200 ? '（已超限，保存会被拒绝）' : '');
  el.style.color = n > 200 ? '#C00000' : '';
}
(function(){
  var t = document.querySelector('TEXTAREA[name=playlist]');
  if(t){ t.addEventListener('input', updateStationCount); updateStationCount(); }
})();
</script>
)HTML";

// 状态页一行：<tr><td class='k'>名称</td><td>值</td></tr>
static inline String rowHtml(const __FlashStringHelper *key, const String &value) {
  String out = F("<tr><td class='k'>");
  out += key;
  out += F("</td><td>");
  out += value;
  out += F("</td></tr>");
  return out;
}

#endif  // WEB_PORTAL_PAGES_H

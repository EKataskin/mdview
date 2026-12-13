/* From a VS Developer Command Prompt in the repository root:
   mkdir .mdview-verify
   copy mdview.css .mdview-verify\
   cl /nologo /utf-8 /Fo.mdview-verify\ /Fe.mdview-verify\search.exe tests\search.c ole32.lib oleaut32.lib uuid.lib advapi32.lib user32.lib gdi32.lib shell32.lib
   .mdview-verify\search.exe */
#include "../mdview.c"

static int check(IWebBrowser2* browser, const wchar_t* code, int line) {
    char result[256] = {0};
    exec_js(browser, L"document.title='script error'");
    exec_js(browser, code);
    if (get_document_title_utf8(browser, result, sizeof(result)) && !strcmp(result,"true")) return 1;
    fprintf(stderr, "Search test failed at line %d (%s)\n", line, result);
    return 0;
}

#define EXPECT(action, condition) \
    if (!check(b, L##action L";document.title=String(" L##condition L")", __LINE__)) return 1

static int test_search(MDViewData* viewer) {
    IWebBrowser2* b = viewer->pBrowser;
    const char* md =
        "кот котик скот кот_1 кот2 (КОТ) кот-ёж. Ёжик\n\n"
        "cat cats cat_2 3cat\n\n"
        "Hello **world** and Hello world and Hello *world*.\n\n"
        "Go [to the](#test) end. Try `inline` + C++ (x.y) [a] here.\n\n"
        "ма**ма** малина\n\n"
        "separate\n\nblocks\n\n"
        "| Left | Right |\n| --- | --- |\n| left | right |\n";
    char* html = build_document(md, "test.md", 0, VIEW_PREVIEW, 0, 100, 100, 0);
    if (!html) return 1;
    navigate_to_html(b,html);
    free(html);
    EXPECT("var ct=document.getElementById('mdv-ct'),original=mdvTextValue(ct),raw=mdvRawAllText()", "original.length>0");
    for (int view=0; view<3; view++) {
        set_view_mode(viewer,(ViewMode)view);
        js_find_apply(viewer,L"кот",0,1);
        EXPECT("", "fm.length===3 && fi===0");
        EXPECT("hkf(0)", "fi===1");
        EXPECT("hkf(1)", "fi===0");
        EXPECT("df('кот',1,1)", "fm.length===2");
        EXPECT("df('кот',0,0)", "fm.length===7");
        EXPECT("df('ёж',0,1)", "fm.length===1");
        EXPECT("df('cat',0,1)", "fm.length===1");
        EXPECT("df('C++',0,1)", "fm.length===1");
        EXPECT("df('(x.y)',0,1)", "fm.length===1");
        EXPECT("df('Hello world',0,1)", "fm.length===(mdvViewMode===1?1:3)");
    }
    EXPECT("", "mdvSplitFindMarks.length===2 && mdvTextValue(mdvSplitFindMarks[1])==='world'");
    EXPECT("fn()", "fi===1 && mdvSplitFindMarks.length===1 && mdvTextValue(mdvSplitFindMarks[0])==='Hello world'");
    EXPECT("fn()", "fi===2 && mdvSplitFindMarks.length===2");
    EXPECT("fn()", "fi===0 && fm[0].length===2 && mdvHasClass(fm[0][1],'hl-a') && !mdvHasClass(fm[2][1],'hl-a')");
    EXPECT("df('ма',0,1)", "fm.length===0");
    EXPECT("df('мама',0,1)", "fm.length===1 && mdvSplitFindMarks.length===2");
    EXPECT("df('Go to the end',0,0)", "fm.length===1 && mdvSplitFindMarks.length===3");
    EXPECT("df('Try inline',1,1)", "fm.length===1 && mdvSplitFindMarks.length===2");
    EXPECT("df('separateblocks',0,0)", "fm.length===0");
    EXPECT("df('leftright',0,0)", "fm.length===0");
    EXPECT("mdvSetView(1);df('Hello **world**',1,0)", "fm.length===1");
    EXPECT("sf();var input=document.getElementById('mdv-fi');input.value='cat';input.oninput()", "!!input._db");
    EXPECT("mdvCloseOverlays()", "!input._db && mdvQSA(document,'.hl').length===0");
    EXPECT("", "mdvTextValue(ct)===original && mdvRawAllText()===raw");
    return 0;
}

static int test_collapse(MDViewData* viewer) {
    IWebBrowser2* b=viewer->pBrowser;
    char md[10000]="~~~\n";
    for(int i=0;i<55;i++)strcat(md,"one two three\n");
    strcat(md,"find_me\n~~~\n\n> ");
    for(int i=0;i<300;i++)strcat(md,"test quote ");
    strcat(md,"\n\n~~~\nshort\n~~~\n");
    for(int k=0;k<4;k++){
        /* Defaults, fully disabled, quotes only, both. */
        if(k>0){
            g_settings.collapseCode=k==3;
            g_settings.collapseQuotes=k>=2;
        }
        if(k>=2){g_settings.collapseThreshold=500;g_settings.collapseHeight=300;}
        char* html=build_document(md,"test.md",0,VIEW_PREVIEW,0,100,100,0);
        if(!html)return 1;
        navigate_to_html(b,html);free(html);
        EXPECT("var ct=document.getElementById('mdv-ct'),p=ct.getElementsByTagName('pre')[0],q=ct.getElementsByTagName('blockquote')[0]", "p.scrollHeight>900 && q.scrollHeight>900");
        EXPECT("","!!q._mdvButton===!!mdvCollapseQuotes && !!p._mdvButton===!!mdvCollapseCode");
        if(k==0){
            EXPECT("", "p.offsetHeight===600 && !mdvRawPane()._mdvButton");
            EXPECT("df('Show more',0,0)", "fm.length===0");
            EXPECT("df('find_me',0,0)", "fm.length===1 && p.offsetHeight>900 && p._mdvOpen");
            EXPECT("cf();p._mdvButton.click()", "p.offsetHeight===600");
            EXPECT("mdvZoom=50;af()", "!p._mdvButton && p.offsetHeight<900");
            EXPECT("zr()", "!!p._mdvButton && p.offsetHeight===600");
            EXPECT("p._mdvButton.click();mdvZoom=50;af();zr();ttoc();mdvSetFit(65);mdvSetView(2)", "p._mdvOpen && p.offsetHeight>900");
            EXPECT("mdvSetView(1);mdvSetView(0);mdvRefreshCollapse()", "p._mdvOpen && mdvQSA(ct,'.mdv-expand-btn').length===1");
        }else if(k==1){
            EXPECT("", "mdvQSA(ct,'.mdv-expand-btn').length===0");
        }else{
            EXPECT("", "q.offsetHeight===300");
            EXPECT("df('quote',0,1)", "q.offsetHeight>500");
        }
    }
    return 0;
}

int main(void) {
    if (FAILED(OleInitialize(NULL))) return 1;
    MDViewData viewer={0};
    SiteImpl* site=NULL;
    HWND host=CreateWindowW(L"STATIC",L"",WS_POPUP,0,0,960,640,NULL,NULL,NULL,NULL);
    if (!host || FAILED(create_browser(host,&viewer.pBrowser,&viewer.pOleObj,&site))) return 1;
    IWebBrowser2_put_Silent(viewer.pBrowser,VARIANT_TRUE);
    int rc=test_search(&viewer) || test_collapse(&viewer);
    IWebBrowser2_Release(viewer.pBrowser);
    IOleObject_Close(viewer.pOleObj,OLECLOSE_NOSAVE);
    IOleObject_Release(viewer.pOleObj);
    CS_Release(&site->clientSite);
    DestroyWindow(host);
    OleUninitialize();
    if (!rc) puts("PASS search and collapsible blocks in Preview, Code and Split");
    return rc;
}

/**
 * @file    app_menu.h
 * @brief   OLED 菜单应用接口（EC11 编码器 + 按键）
 */
#ifndef __APP_MENU_H__
#define __APP_MENU_H__

#ifdef __cplusplus
extern "C" {
#endif

/** @brief 初始化 EC11、菜单树并渲染主菜单（调度器启动前调用） */
void AppMenu_Init(void);

/** @brief 非阻塞菜单任务：按键扫描、事件注入、按需刷新（UI 任务周期调用） */
void AppMenu_Task(void);

#ifdef __cplusplus
}
#endif

#endif /* __APP_MENU_H__ */

/**
 * @file    app_menu.h
 * @brief   OLED 菜单应用接口（EC11 编码器 + 按键）
 * @details 菜单树与波形页状态集中在本模块；所有函数都在 UI 任务上下文调用，
 *          不可重入，也不可直接从中断中调用。
 */
#ifndef PROJECT_APP_MENU_H
#define PROJECT_APP_MENU_H

#ifdef __cplusplus
extern "C" {
#endif

/** @brief 初始化 EC11、菜单树并渲染主菜单（调度器启动前调用） */
void AppMenu_Init(void);

/**
 * @brief 非阻塞菜单任务：按键扫描、事件注入、按需刷新
 * @note 由 UI 任务周期调用；内部按 5 ms 节拍扫描按键，ADC 页按 100 ms 刷新，
 *       其余页面仅在事件导致菜单变脏时重绘。
 */
void AppMenu_Task(void);

#ifdef __cplusplus
}
#endif

#endif /* PROJECT_APP_MENU_H */

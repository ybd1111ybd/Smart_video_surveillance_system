# Contract: Database Schema

## Purpose

定义报警记录、摄像头配置和 ROI 配置的 SQLite 存储边界。

## Current Status

已创建初始 schema 文件：`database/schema.sql`。

## Tables To Define

- `alarm_table`
- `camera_table`
- `roi_table`
- `system_config_table`

## Rule

数据库 schema 一旦被客户端和服务器共同依赖，修改时必须同步更新本文件和 `database/schema.sql`。

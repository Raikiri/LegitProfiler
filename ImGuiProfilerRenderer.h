#pragma once

#include "ProfilerTask.h"
#include "imgui.h"
#include <array>
#include <map>
#include <vector>

namespace ImGuiUtils
{
  inline glm::vec2 Vec2(ImVec2 vec)
  {
    return glm::vec2(vec.x, vec.y);
  }
  class ProfilerGraph
  {
  public:
    int frame_width;
    int frame_spacing;
    bool use_colored_legend_text;

    ProfilerGraph(size_t frames_count)
    {
      frames.resize(frames_count);
      for (auto &frame : frames)
        frame.tasks.reserve(100);
      frame_width = 3;
      frame_spacing = 1;
      use_colored_legend_text = false;
    }

    void LoadFrameData(const legit::ProfilerTask *tasks, size_t count)
    {
      auto &curr_frame = frames[curr_frame_index];
      curr_frame.tasks.resize(0);
      curr_frame.total_time = 0.0f;
      for (size_t task_index = 0; task_index < count; task_index++)
      {
        if (task_index == 0)
          curr_frame.tasks.push_back(tasks[task_index]);
        else
        {
          if (tasks[task_index - 1].color != tasks[task_index].color || tasks[task_index - 1].name != tasks[task_index].name)
          {
            curr_frame.tasks.push_back(tasks[task_index]);
          }
          else
          {
            curr_frame.tasks.back().end_time = tasks[task_index].end_time;
          }
        }
        curr_frame.total_time += tasks[task_index].end_time - tasks[task_index].start_time;
      }
      curr_frame.task_stats_index.resize(curr_frame.tasks.size());

      for (size_t task_index = 0; task_index < curr_frame.tasks.size(); task_index++)
      {
        auto &task = curr_frame.tasks[task_index];
        auto it = task_name_to_stats_index.find(task.name);
        if (it == task_name_to_stats_index.end())
        {
          task_name_to_stats_index[task.name] = task_stats.size();
          TaskStats task_stat;
          task_stat.max_time = -1.0;
          task_stats.push_back(task_stat);
        }
        curr_frame.task_stats_index[task_index] = task_name_to_stats_index[task.name];
      }
      curr_frame_index = (curr_frame_index + 1) % frames.size();

      RebuildTaskStats(curr_frame_index, 300/*frames.size()*/);
    }
    float GetTotalTaskTime(int frame_index_offset)
    {
      return frames[GetCurrFrameIndex(frame_index_offset)].total_time;
    }
    void RenderTimings(int graph_width, int legend_width, int height, int frame_index_offset, float max_frame_time)
    {
      ImDrawList* draw_list = ImGui::GetWindowDrawList();
      const glm::vec2 widget_pos = Vec2(ImGui::GetCursorScreenPos());
      RenderGraph(draw_list, widget_pos, glm::vec2(graph_width, height), frame_index_offset, max_frame_time);
      RenderLegend(draw_list, widget_pos + glm::vec2(graph_width, 0.0f), glm::vec2(legend_width, height), frame_index_offset, max_frame_time);
      ImGui::Dummy(ImVec2(float(graph_width + legend_width), float(height)));
    }

    /*void bla()
    {

    }*/
  private:
    size_t GetCurrFrameIndex(size_t frame_index_offset)
    {
      return (curr_frame_index - frame_index_offset - 1 + 2 * frames.size()) % frames.size();
    }
    void RebuildTaskStats(size_t end_frame, size_t frames_count)
    {
      for (auto &task_stat : task_stats)
      {
        task_stat.max_time = -1.0f;
        task_stat.priority_order = size_t(-1);
        task_stat.on_screen_index = size_t(-1);
      }

      for (size_t frame_number = 0; frame_number < frames_count; frame_number++)
      {
        size_t frame_index = (end_frame - 1 - frame_number + frames.size()) % frames.size();
        auto &frame = frames[frame_index];
        for (size_t task_index = 0; task_index < frame.tasks.size(); task_index++)
        {
          auto &task = frame.tasks[task_index];
          auto &stats = task_stats[frame.task_stats_index[task_index]];
          stats.max_time = std::max(stats.max_time, task.end_time - task.start_time);
        }
      }
      std::vector<size_t> stat_priorities;
      stat_priorities.resize(task_stats.size());
      for(size_t stat_index = 0; stat_index < task_stats.size(); stat_index++)
        stat_priorities[stat_index] = stat_index;

      std::sort(stat_priorities.begin(), stat_priorities.end(), [this](size_t left, size_t right) {return task_stats[left].max_time > task_stats[right].max_time; });
      for (size_t stat_number = 0; stat_number < task_stats.size(); stat_number++)
      {
        size_t stat_index = stat_priorities[stat_number];
        task_stats[stat_index].priority_order = stat_number;
      }
    }
    void RenderGraph(ImDrawList *draw_list, glm::vec2 graph_pos, glm::vec2 graph_size, size_t frame_index_offset, float max_frame_time)
    {
      Rect(draw_list, graph_pos, graph_pos + graph_size, 0xffffffff, false);
      float height_threshold = 1.0f;

      for (size_t frame_number = 0; frame_number < frames.size(); frame_number++)
      {
        size_t frame_index = GetCurrFrameIndex(frame_index_offset + frame_number);

        glm::vec2 frame_pos = graph_pos + glm::vec2(graph_size.x - 1 - frame_width - (frame_width + frame_spacing) * frame_number, graph_size.y - 1);
        if (frame_pos.x < graph_pos.x + 1)
          break;
        glm::vec2 task_pos = frame_pos + glm::vec2(0.0f, 0.0f);
        auto &frame = frames[frame_index];
        for (const auto& task : frame.tasks)
        {
          float task_start_height = (float(task.start_time) / max_frame_time) * graph_size.y;
          float task_end_height = (float(task.end_time) / max_frame_time) * graph_size.y;
          //taskMaxCosts[task.name] = std::max(taskMaxCosts[task.name], task.endTime - task.startTime);
          if (abs(task_end_height - task_start_height) > height_threshold)
            Rect(draw_list, task_pos + glm::vec2(0.0f, -task_start_height), task_pos + glm::vec2(frame_width, -task_end_height), task.color, true);
        }
      }
    }
    void RenderLegend(ImDrawList *draw_list, glm::vec2 legend_pos, glm::vec2 legend_size, size_t frame_index_offset, float max_frame_time)
    {
      float marker_left_rect_margin = 3.0f;
      float marker_left_rect_width = 5.0f;
      float marker_mid_width = 30.0f;
      float marker_right_rect_width = 10.0f;
      float marker_rigth_rect_margin = 3.0f;
      float marker_right_rect_height = 10.0f;
      float marker_right_rect_spacing = 4.0f;
      float name_offset = 30.0f;
      glm::vec2 text_margin = glm::vec2(5.0f, -3.0f);

      auto &curr_frame = frames[GetCurrFrameIndex(frame_index_offset)];
      size_t max_tasks_count = size_t(legend_size.y / (marker_right_rect_height + marker_right_rect_spacing));

      for (auto &task_stat : task_stats)
      {
        task_stat.on_screen_index = size_t(-1);
      }

      size_t tasks_to_show = std::min<size_t>(task_stats.size(), max_tasks_count);
      size_t tasks_shown_count = 0;
      for (size_t task_index = 0; task_index < curr_frame.tasks.size(); task_index++)
      {
        auto &task = curr_frame.tasks[task_index];
        auto &stat = task_stats[curr_frame.task_stats_index[task_index]];

        if (stat.priority_order >= tasks_to_show)
          continue;

        if (stat.on_screen_index == size_t(-1))
        {
          stat.on_screen_index = tasks_shown_count++;
        }
        else
          continue;
        float task_start_height = (float(task.start_time) / max_frame_time) * legend_size.y;
        float task_end_height = (float(task.end_time) / max_frame_time) * legend_size.y;

        glm::vec2 marker_left_rect_min = legend_pos + glm::vec2(marker_left_rect_margin, legend_size.y);
        glm::vec2 marker_left_rect_max = marker_left_rect_min + glm::vec2(marker_left_rect_width, 0.0f);
        marker_left_rect_min.y -= task_start_height;
        marker_left_rect_max.y -= task_end_height;

        glm::vec2 marker_right_rect_min = legend_pos + glm::vec2(marker_left_rect_margin + marker_left_rect_width + marker_mid_width, legend_size.y - marker_rigth_rect_margin - (marker_right_rect_height + marker_right_rect_spacing) * stat.on_screen_index);
        glm::vec2 marker_right_rect_max = marker_right_rect_min + glm::vec2(marker_right_rect_width, -marker_right_rect_height);
        RenderTaskMarker(draw_list, marker_left_rect_min, marker_left_rect_max, marker_right_rect_min, marker_right_rect_max, task.color);

        uint32_t text_color = use_colored_legend_text ? task.color : legit::Colors::imgui_text;// task.color;

        float task_time_ms = float(task.end_time - task.start_time);
        std::ostringstream time_text;
        time_text.precision(2);
        time_text << std::fixed << std::string("[") << (task_time_ms * 1000.0f);

        Text(draw_list, marker_right_rect_max + text_margin, text_color, time_text.str().c_str());
        Text(draw_list, marker_right_rect_max + text_margin + glm::vec2(name_offset, 0.0f), text_color, (std::string("ms] ") + task.name).c_str());
      }

      /*
      struct PriorityEntry
      {
        bool isUsed;
        legit::ProfilerTask task;
      };
      std::map<std::string, PriorityEntry> priorityEntries;
      for (auto priorityTask : priorityTasks)
      {
        PriorityEntry entry;
        entry.task = frames[priorityTask.frameIndex].tasks[priorityTask.taskIndex];
        entry.isUsed = false;
        priorityEntries[entry.task.name] = entry;
      }
      size_t shownTasksCount = 0;
      for (size_t taskIndex = 0; taskIndex < currFrame.tasks.size(); taskIndex++)
      {
        auto &task = currFrame.tasks[taskIndex];
        auto it = priorityEntries.find(task.name);
        if (it != priorityEntries.end() && !it->second.isUsed)
        {
          it->second.isUsed = true;

          float taskStartHeight = (float(task.startTime) / maxFrameTime) * legendSize.y;
          float taskEndHeight = (float(task.endTime) / maxFrameTime) * legendSize.y;


          glm::vec2 markerLeftRectMin = legendPos + glm::vec2(markerLeftRectMargin, legendSize.y);
          glm::vec2 markerLeftRectMax = markerLeftRectMin + glm::vec2(markerLeftRectWidth, 0.0f);
          markerLeftRectMin.y -= taskStartHeight;
          markerLeftRectMax.y -= taskEndHeight;

          glm::vec2 markerRightRectMin = legendPos + glm::vec2(markerLeftRectMargin + markerLeftRectWidth + markerMidWidth, legendSize.y - markerRigthRectMargin - (markerRightRectHeight + markerRightRectSpacing) * shownTasksCount);
          glm::vec2 markerRightRectMax = markerRightRectMin + glm::vec2(markerRightRectWidth, -markerRightRectHeight);
          RenderTaskMarker(drawList, markerLeftRectMin, markerLeftRectMax, markerRightRectMin, markerRightRectMax, task.color);

          uint32_t textColor = legit::Colors::imguiText;// task.color;

          float taskTimeMs = float(task.endTime - task.startTime);
          std::ostringstream timeText;
          timeText.precision(2);
          timeText << std::fixed << std::string("[") << (taskTimeMs * 1000.0f);

          Text(drawList, markerRightRectMax + textMargin, textColor, timeText.str().c_str());
          Text(drawList, markerRightRectMax + textMargin + glm::vec2(nameOffset, 0.0f), textColor, (std::string("ms] ") + task.name).c_str());
          shownTasksCount++;
        }
      }*/

      /*for (size_t priorityTaskIndex = 0; priorityTaskIndex < priorityTasks.size(); priorityTaskIndex++)
      {
        auto &priorityTask = priorityTasks[priorityTaskIndex];
        auto &globalTask = frames[priorityTask.frameIndex].tasks[priorityTask.taskIndex];

        size_t lastFrameTaskIndex = currFrame.FindTask(globalTask.name);

        glm::vec2 taskPos = legendPos + marginSpacing + glm::vec2(0.0f, markerHeight) + glm::vec2(0.0f, (markerHeight + itemSpacing) * priorityTaskIndex);
        Rect(drawList, taskPos, taskPos + glm::vec2(markerHeight, -markerHeight), task.color, true);
        Text(drawList, taskPos + textOffset, 0xffffffff, task.name.c_str());
      }*/
    }

    static void Rect(ImDrawList *draw_list, glm::vec2 min_point, glm::vec2 max_point, uint32_t col, bool filled = true)
    {
      if(filled)
        draw_list->AddRectFilled(ImVec2(min_point.x, min_point.y), ImVec2(max_point.x, max_point.y), col);
      else
        draw_list->AddRect(ImVec2(min_point.x, min_point.y), ImVec2(max_point.x, max_point.y), col);
    }
    static void Text(ImDrawList *draw_list, glm::vec2 point, uint32_t col, const char *text)
    {
      draw_list->AddText(ImVec2(point.x, point.y), col, text);
    }
    static void Triangle(ImDrawList *draw_list, std::array<glm::vec2, 3> points, uint32_t col, bool filled = true)
    {
      if (filled)
        draw_list->AddTriangleFilled(ImVec2(points[0].x, points[0].y), ImVec2(points[1].x, points[1].y), ImVec2(points[2].x, points[2].y), col);
      else
        draw_list->AddTriangle(ImVec2(points[0].x, points[0].y), ImVec2(points[1].x, points[1].y), ImVec2(points[2].x, points[2].y), col);
    }
    static void RenderTaskMarker(ImDrawList *draw_list, glm::vec2 left_min_point, glm::vec2 left_max_point, glm::vec2 right_min_point, glm::vec2 right_max_point, uint32_t col)
    {
      Rect(draw_list, left_min_point, left_max_point, col, true);
      Rect(draw_list, right_min_point, right_max_point, col, true);
      std::array<ImVec2, 4> points = {
        ImVec2(left_max_point.x, left_min_point.y),
        ImVec2(left_max_point.x, left_max_point.y),
        ImVec2(right_min_point.x, right_max_point.y),
        ImVec2(right_min_point.x, right_min_point.y)
      };
      draw_list->AddConvexPolyFilled(points.data(), int(points.size()), col);
    }
    struct FrameData
    {
      std::vector<legit::ProfilerTask> tasks;
      std::vector<size_t> task_stats_index;
      float total_time;
    };

    struct TaskStats
    {
      double max_time;
      size_t priority_order;
      size_t on_screen_index;
    };
    std::vector<TaskStats> task_stats;
    std::map<std::string, size_t> task_name_to_stats_index;

    /*struct PriorityTask
    {
      size_t frameIndex;
      size_t taskIndex;
    };
    std::vector<PriorityTask> priorityTasks;*/
    std::vector<FrameData> frames;
    size_t curr_frame_index = 0;
  };

  class ProfilersWindow
  {
  public:
    ProfilersWindow(float max_frame_time = 1.0f / 60.0f):
      cpu_graph(300),
      gpu_graph(300),
      max_frame_time(max_frame_time)
    {
      stop_profiling = false;
      frame_offset = 0;
      frame_width = 3;
      frame_spacing = 1;
      use_colored_legend_text = true;
      prev_fps_frame_time = std::chrono::system_clock::now();
      fps_frames_count = 0;
      avg_frame_time = 1.0f;
    }
    void Render()
    {
      fps_frames_count++;
      auto curr_frame_time = std::chrono::system_clock::now();
      {
        float fps_delta_time = std::chrono::duration<float>(curr_frame_time - prev_fps_frame_time).count();
        if (fps_delta_time > 0.5f)
        {
          this->avg_frame_time = fps_delta_time / float(fps_frames_count);
          fps_frames_count = 0;
          prev_fps_frame_time = curr_frame_time;
        }
      }

      std::stringstream title;
      title.precision(2);
      title << std::fixed << "Legit profiler [" << 1.0f / avg_frame_time << "fps\t" << " cpu: " << cpu_graph.GetTotalTaskTime(frame_offset) * 1000.0f << "ms gpu: " << gpu_graph.GetTotalTaskTime(frame_offset) * 1000.0f << "ms]###ProfilerWindow";
      //###AnimatedTitle
      ImGui::Begin(title.str().c_str(), 0, ImGuiWindowFlags_NoScrollbar);
      /*if (ImGui::BeginMenuBar())
      {
        if (ImGui::BeginMenu("Menu"))
        {
        }
      }
      ImGui::EndMenuBar();*/
      ImVec2 canvas_size = ImGui::GetContentRegionAvail();

      int size_margin = int(ImGui::GetStyle().ItemSpacing.y);
      int max_graph_height = 300;
      int available_graph_height = (int(canvas_size.y) - size_margin) / 2;
      int graph_height = std::min(max_graph_height, available_graph_height);
      int legend_width = 200;
      int graph_width = int(canvas_size.x) - legend_width;
      gpu_graph.RenderTimings(graph_width, legend_width, graph_height, frame_offset, max_frame_time);
      cpu_graph.RenderTimings(graph_width, legend_width, graph_height, frame_offset, max_frame_time);
      if (graph_height * 2 + size_margin + size_margin < canvas_size.y)
      {
        ImGui::Columns(2);
        size_t text_size = 50;
        ImGui::Checkbox("Stop profiling", &stop_profiling);
        //ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - textSize);
        ImGui::Checkbox("Colored legend text", &use_colored_legend_text);
        ImGui::DragInt("Frame offset", &frame_offset, 1.0f, 0, 400);
        ImGui::NextColumn();

        ImGui::SliderInt("Frame width", &frame_width, 1, 4);
        ImGui::SliderInt("Frame spacing", &frame_spacing, 0, 2);
        ImGui::SliderFloat("Transparency", &ImGui::GetStyle().Colors[ImGuiCol_WindowBg].w, 0.0f, 1.0f);
        ImGui::Columns(1);
      }
      if (!stop_profiling)
        frame_offset = 0;
      gpu_graph.frame_width = frame_width;
      gpu_graph.frame_spacing = frame_spacing;
      gpu_graph.use_colored_legend_text = use_colored_legend_text;
      cpu_graph.frame_width = frame_width;
      cpu_graph.frame_spacing = frame_spacing;
      cpu_graph.use_colored_legend_text = use_colored_legend_text;

      ImGui::End();
    }
    bool stop_profiling;
    int frame_offset;
    ProfilerGraph cpu_graph;
    ProfilerGraph gpu_graph;
    int frame_width;
    int frame_spacing;
    bool use_colored_legend_text;
    using TimePoint = std::chrono::time_point<std::chrono::system_clock>;
    TimePoint prev_fps_frame_time;
    size_t fps_frames_count;
    float avg_frame_time;
    float max_frame_time;
  };
}


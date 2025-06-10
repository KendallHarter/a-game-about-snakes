#![cfg_attr(all(target_os = "windows", not(debug_assertions),), windows_subsystem = "windows")]

// Trying to use rcd::MessageDialogue to show errors resulted in them
// not showing and the application hanging... not sure why
// Just use panics instead for the moment
// It seems like it spawns in the background, see:
// https://discourse.iced.rs/t/running-a-task-to-its-completion/552
// Figure out how to fix this eventually

fn main() -> iced::Result {
   iced::application(
      "Battle Animation Editor",
      BattleAnimEditor::update,
      BattleAnimEditor::view,
   )
   .antialiasing(true)
   .centered()
   .resizable(true)
   .window_size((1000.0, 650.0))
   .subscription(&BattleAnimEditor::subscription)
   .theme(|_| iced::Theme::Dark)
   .run()
}

#[derive(Clone)]
struct KeyFrame {
   delta_x: i8,
   delta_x_str: String,
   delta_y: i8,
   delta_y_str: String,
   length: u8,
   length_str: String,
   image_path: String,
   image: Option<iced::widget::image::Handle>,
   reversed_image: Option<iced::widget::image::Handle>,
}

#[derive(serde::Deserialize, serde::Serialize)]
struct SaveFrame {
   delta_x: i8,
   delta_y: i8,
   length: u8,
   image_path: String,
   image_name: String,
}

#[derive(serde::Deserialize, serde::Serialize)]
struct SaveData {
   frames: Vec<SaveFrame>,
   enemy_x: i8,
   enemy_y: i8,
   player_x: i8,
   player_y: i8,
}

impl Default for KeyFrame {
   fn default() -> Self {
      Self {
         delta_x: 0,
         delta_x_str: String::new(),
         delta_y: 0,
         delta_y_str: String::new(),
         length: 1,
         length_str: "1".into(),
         image_path: String::new(),
         image: None,
         reversed_image: None,
      }
   }
}

struct BattleAnimEditor {
   enemy_sprite: iced::widget::image::Handle,
   player_sprite: iced::widget::image::Handle,
   target_group: bool,
   red: f32,
   green: f32,
   blue: f32,
   enemy_start_x: i8,
   enemy_x_str: String,
   enemy_start_y: i8,
   enemy_y_str: String,
   player_start_x: i8,
   player_x_str: String,
   player_start_y: i8,
   player_y_str: String,
   key_frames: Vec<KeyFrame>,
   is_playing: bool,
   is_looping: bool,
   active_key_frame: usize,
   cur_anim_frame: usize,
}

impl Default for BattleAnimEditor {
   fn default() -> Self {
      Self {
         enemy_sprite: iced::widget::image::Handle::from_bytes(include_bytes!("../assets/enemy.png").as_slice()),
         player_sprite: iced::widget::image::Handle::from_bytes(include_bytes!("../assets/player.png").as_slice()),
         target_group: false,
         red: 0.5,
         green: 0.5,
         blue: 0.5,
         enemy_start_x: 0,
         enemy_x_str: String::new(),
         enemy_start_y: 0,
         enemy_y_str: String::new(),
         player_start_x: 0,
         player_x_str: String::new(),
         player_start_y: 0,
         player_y_str: String::new(),
         key_frames: vec![],
         is_playing: false,
         is_looping: true,
         active_key_frame: 0,
         cur_anim_frame: 0,
      }
   }
}

#[derive(Clone, Debug)]
enum Message {
   SelectEnemyFile,
   SelectPlayerFile,
   EnemyFileSelected(Option<rfd::FileHandle>),
   PlayerFileSelected(Option<rfd::FileHandle>),
   TargetGroup(bool),
   IsLooping(bool),
   RedChanged(f32),
   GreenChanged(f32),
   BlueChanged(f32),
   PlayStop,
   NewKeyFrame,
   DeltaXChanged(String),
   DeltaYChanged(String),
   FrameLengthChanged(String),
   EnemyStartXChanged(String),
   EnemyStartYChanged(String),
   PlayerStartXChanged(String),
   PlayerStartYChanged(String),
   LoadKeyFrameImage,
   KeyFrameImageSelected(Option<rfd::FileHandle>),
   RemoveKeyFrameImage,
   KeyFrameChanged(usize),
   DeleteKeyFrame,
   Tick,
   SaveButton,
   LoadButton,
   SaveFile(Option<rfd::FileHandle>),
   LoadFile(Option<rfd::FileHandle>),
}

impl BattleAnimEditor {
   fn update(&mut self, message: Message) -> iced::Task<Message> {
      match message {
         Message::SelectEnemyFile => {
            return iced::Task::perform(rfd::AsyncFileDialog::new().pick_file(), Message::EnemyFileSelected);
         }
         Message::SelectPlayerFile => {
            return iced::Task::perform(rfd::AsyncFileDialog::new().pick_file(), Message::PlayerFileSelected);
         }
         Message::EnemyFileSelected(file_handle) => {
            if let Some(handle) = file_handle {
               self.enemy_sprite = iced::widget::image::Handle::from_path(handle.path());
            }
         }
         Message::PlayerFileSelected(file_handle) => {
            if let Some(handle) = file_handle {
               self.player_sprite = iced::widget::image::Handle::from_path(handle.path());
            }
         }
         Message::TargetGroup(t) => {
            self.target_group = t;
         }
         Message::IsLooping(b) => {
            self.is_looping = b;
         }
         Message::RedChanged(val) => {
            self.red = val;
         }
         Message::GreenChanged(val) => {
            self.green = val;
         }
         Message::BlueChanged(val) => {
            self.blue = val;
         }
         Message::PlayStop => {
            self.is_playing = !self.is_playing;
            self.cur_anim_frame = 0;
         }
         Message::NewKeyFrame => {
            self.key_frames.push(KeyFrame::default());
            self.active_key_frame = self.key_frames.len() - 1;
         }
         Message::DeltaXChanged(s) => {
            if let Ok(val) = s.parse::<i8>() {
               self.cur_frame_mut().delta_x = val;
            }
            self.cur_frame_mut().delta_x_str = s;
         }
         Message::DeltaYChanged(s) => {
            if let Ok(val) = s.parse::<i8>() {
               self.cur_frame_mut().delta_y = val;
            }
            self.cur_frame_mut().delta_y_str = s;
         }
         Message::FrameLengthChanged(s) => {
            if let Ok(val) = s.parse::<u8>() {
               if val > 0 {
                  self.cur_frame_mut().length = val;
                  self.cur_anim_frame = 0;
               }
            }
            self.cur_frame_mut().length_str = s;
         }
         Message::EnemyStartXChanged(s) => {
            if let Ok(val) = s.parse::<i8>() {
               self.enemy_start_x = val;
            }
            self.enemy_x_str = s;
         }
         Message::EnemyStartYChanged(s) => {
            if let Ok(val) = s.parse::<i8>() {
               self.enemy_start_y = val;
            }
            self.enemy_y_str = s;
         }
         Message::PlayerStartXChanged(s) => {
            if let Ok(val) = s.parse::<i8>() {
               self.player_start_x = val;
            }
            self.player_x_str = s;
         }
         Message::PlayerStartYChanged(s) => {
            if let Ok(val) = s.parse::<i8>() {
               self.player_start_y = val;
            }
            self.player_y_str = s;
         }
         Message::LoadKeyFrameImage => {
            return iced::Task::perform(rfd::AsyncFileDialog::new().pick_file(), Message::KeyFrameImageSelected);
         }
         Message::KeyFrameImageSelected(file_handle) => {
            if let Some(handle) = file_handle {
               self.cur_frame_mut().image = Some(Self::load_key_frame(handle.path(), false));
               self.cur_frame_mut().reversed_image = Some(Self::load_key_frame(handle.path(), true));
               self.cur_frame_mut().image_path = handle.path().to_string_lossy().to_string();
            }
         }
         Message::RemoveKeyFrameImage => {
            self.cur_frame_mut().image = None;
            self.cur_frame_mut().reversed_image = None;
            self.cur_frame_mut().image_path = String::new();
         }
         Message::KeyFrameChanged(frame) => {
            self.active_key_frame = frame;
         }
         Message::DeleteKeyFrame => {
            self.key_frames.remove(self.active_key_frame);
            self.active_key_frame = if self.active_key_frame == 0 {
               0
            } else {
               self.active_key_frame - 1
            };
         }
         Message::Tick => {
            self.cur_anim_frame += 1;
            if self.cur_anim_frame
               >= self
                  .key_frames
                  .iter()
                  .map(|x| usize::from(x.length))
                  .reduce(|acc, l| acc + l)
                  .unwrap_or(1)
            {
               self.cur_anim_frame = 0;
               if !self.is_looping {
                  self.is_playing = false;
               }
            }
         }
         Message::SaveButton => {
            return iced::Task::perform(
               rfd::AsyncFileDialog::new()
                  .set_directory(std::env::current_dir().unwrap())
                  .save_file(),
               Message::SaveFile,
            );
         }
         Message::LoadButton => {
            return iced::Task::perform(
               rfd::AsyncFileDialog::new()
                  .set_directory(std::env::current_dir().unwrap())
                  .pick_file(),
               Message::LoadFile,
            );
         }
         Message::SaveFile(file_handle) => {
            if let Some(handle) = file_handle {
               if let Some(file) = match std::fs::File::create(handle.path()) {
                  Err(why) => {
                     panic!("{why}");
                     // rfd::MessageDialog::new()
                     //    .set_title("Save Error")
                     //    .set_level(rfd::MessageLevel::Error)
                     //    .set_buttons(rfd::MessageButtons::Ok)
                     //       .set_description(why.to_string())
                     //       .show();
                     // None
                  }
                  Ok(file) => Some(file),
               } {
                  let to_write = SaveData {
                     frames: self
                        .key_frames
                        .clone()
                        .iter_mut()
                        .map(|f| {
                           if f.image_path.is_empty() {
                              SaveFrame {
                                 delta_x: f.delta_x,
                                 delta_y: f.delta_y,
                                 length: f.length,
                                 image_path: String::new(),
                                 image_name: String::new(),
                              }
                           } else {
                              let rel_path = pathdiff::diff_paths(
                                 std::path::absolute(std::path::Path::new(&f.image_path)).unwrap(),
                                 handle.path().parent().unwrap(),
                              )
                              .unwrap();
                              SaveFrame {
                                 delta_x: f.delta_x,
                                 delta_y: f.delta_y,
                                 length: f.length,
                                 image_path: rel_path.to_string_lossy().to_string().replace('\\', "/"),
                                 image_name: rel_path.file_name().unwrap().to_string_lossy().to_string(),
                              }
                           }
                        })
                        .collect(),
                     enemy_x: self.enemy_start_x,
                     enemy_y: self.enemy_start_y,
                     player_x: self.player_start_x,
                     player_y: self.player_start_y,
                  };
                  match &serde_json::to_writer_pretty(file, &to_write) {
                     Err(why) => {
                        panic!("{why}");
                        // rfd::MessageDialog::new()
                        //    .set_title("Save Error")
                        //    .set_level(rfd::MessageLevel::Error)
                        //    .set_buttons(rfd::MessageButtons::Ok)
                        //    .set_description(why.to_string())
                        //    .show();
                     }
                     Ok(()) => println!("Saved"),
                  }
               }
            }
         }
         Message::LoadFile(file_handle) => {
            use serde::Deserialize;
            if let Some(handle) = file_handle {
               if let Some(file) = match std::fs::File::open(handle.path()) {
                  Err(why) => {
                     panic!("{why}");
                     // rfd::MessageDialog::new()
                     //    .set_title("Load Error")
                     //    .set_level(rfd::MessageLevel::Error)
                     //    .set_buttons(rfd::MessageButtons::Ok)
                     //    .set_description(why.to_string())
                     //    .show();
                     // None
                  }
                  Ok(file) => Some(file),
               } {
                  if let Some(data) = match SaveData::deserialize(&mut serde_json::Deserializer::from_reader(file)) {
                     Err(why) => {
                        panic!("{why}");
                        // rfd::MessageDialog::new()
                        //    .set_title("Load Error")
                        //    .set_level(rfd::MessageLevel::Error)
                        //    .set_buttons(rfd::MessageButtons::Ok)
                        //    .set_description(why.to_string())
                        //    .show();
                        // None
                     }
                     Ok(data) => Some(data),
                  } {
                     // There's gotta be a better way to do this...
                     self.enemy_start_x = data.enemy_x;
                     self.enemy_x_str = self.enemy_start_x.to_string();
                     self.enemy_start_y = data.enemy_y;
                     self.enemy_y_str = self.enemy_start_y.to_string();
                     self.cur_anim_frame = 0;
                     self.player_start_x = data.player_x;
                     self.player_x_str = self.player_start_x.to_string();
                     self.player_start_y = data.player_y;
                     self.player_y_str = self.player_start_y.to_string();
                     self.is_playing = false;
                     self.key_frames = data
                        .frames
                        .iter()
                        .map(|f| {
                           // Rebase the relative path to the path of the loaded file
                           if f.image_path.is_empty() {
                              KeyFrame {
                                 delta_x: f.delta_x,
                                 delta_x_str: f.delta_x.to_string(),
                                 delta_y: f.delta_y,
                                 delta_y_str: f.delta_y.to_string(),
                                 length: f.length,
                                 length_str: f.length.to_string(),
                                 image_path: String::new(),
                                 image: None,
                                 reversed_image: None,
                              }
                           } else {
                              let image_path: std::path::PathBuf = [
                                 handle.path().parent().unwrap().to_path_buf(),
                                 std::path::PathBuf::from(&f.image_path),
                              ]
                              .iter()
                              .collect();
                              KeyFrame {
                                 delta_x: f.delta_x,
                                 delta_x_str: f.delta_x.to_string(),
                                 delta_y: f.delta_y,
                                 delta_y_str: f.delta_y.to_string(),
                                 length: f.length,
                                 length_str: f.length.to_string(),
                                 image_path: image_path.clone().to_string_lossy().to_string(),
                                 image: Some(Self::load_key_frame(&image_path, false)),
                                 reversed_image: Some(Self::load_key_frame(&image_path, true)),
                              }
                           }
                        })
                        .collect();
                  }
               }
            }
         }
      }
      iced::Task::none()
   }

   fn load_key_frame(path: &std::path::Path, reverse_image: bool) -> iced::widget::image::Handle {
      // Make all pixels of the top-left corner color transparent
      let data = image::ImageReader::open(path).unwrap().decode().unwrap();
      let mut img_data = data.into_rgba8();
      assert_eq!(img_data.width(), 32);
      assert_eq!(img_data.height(), 32);
      let upper_corner = img_data.get_pixel(0, 0).to_owned();
      for pixel in img_data.pixels_mut() {
         if *pixel == upper_corner {
            pixel[3] = 0;
         }
      }
      let pixels: Vec<u8> = if reverse_image {
         // This feels gross but it works I guess
         img_data
            .rows_mut()
            .map(|p| p.rev())
            .flat_map(|p| p.flat_map(|x| x.0).collect::<Vec<u8>>())
            .collect()
      } else {
         img_data.pixels().flat_map(|p| p.0).collect()
      };

      iced::widget::image::Handle::from_rgba(32, 32, pixels)
   }

   fn cur_frame(&self) -> &KeyFrame {
      &self.key_frames[self.active_key_frame]
   }

   fn cur_frame_mut(&mut self) -> &mut KeyFrame {
      &mut self.key_frames[self.active_key_frame]
   }

   fn view(&self) -> iced::Element<Message> {
      let controls = iced::widget::row![
         iced::widget::button("Select Enemy Sprite").on_press(Message::SelectEnemyFile),
         iced::widget::button("Select Player Sprite").on_press(Message::SelectPlayerFile),
         iced::widget::checkbox("Target Group", self.target_group).on_toggle(Message::TargetGroup),
         iced::widget::checkbox("Loop", self.is_looping).on_toggle(Message::IsLooping),
         iced::widget::button(if self.is_playing { "Stop" } else { "Play" }).on_press(Message::PlayStop)
      ]
      .spacing(10)
      .padding(10)
      .align_y(iced::Center);

      let color = iced::widget::row![
         iced::widget::slider(0.0..=1.0, self.red, Message::RedChanged).step(0.01),
         iced::widget::slider(0.0..=1.0, self.green, Message::GreenChanged).step(0.01),
         iced::widget::slider(0.0..=1.0, self.blue, Message::BlueChanged).step(0.01),
      ]
      .spacing(10)
      .padding(10)
      .align_y(iced::Center);

      let graphics_and_controls = iced::widget::column![
         iced::widget::canvas(self).width(iced::Fill).height(iced::Fill),
         controls,
         color,
      ]
      .align_x(iced::Center);

      let bottom_controls = iced::widget::column![
         iced::widget::button("Add Key Frame").on_press(Message::NewKeyFrame),
         Self::make_str_input("Enemy X", &self.enemy_x_str, Message::EnemyStartXChanged),
         Self::make_str_input("Enemy Y", &self.enemy_y_str, Message::EnemyStartYChanged),
         Self::make_str_input("Player X", &self.player_x_str, Message::PlayerStartXChanged),
         Self::make_str_input("Player Y", &self.player_y_str, Message::PlayerStartYChanged),
         iced::widget::row![
            iced::widget::button("Save").on_press(Message::SaveButton),
            iced::widget::button("Load").on_press(Message::LoadButton)
         ]
         .align_y(iced::Center)
         .spacing(10)
      ]
      .align_x(iced::Center)
      .spacing(10);
      let key_frame_controls = if self.key_frames.is_empty() {
         bottom_controls
      } else {
         // This is a limitation of Iced as far as I can tell so allow the cast
         #[allow(clippy::cast_precision_loss)]
         let max_slider = (self.key_frames.len() - 1) as f64;
         // I don't like this clone but I couldn't figure out how to avoid it
         let img = self
            .cur_frame()
            .image
            .clone()
            .unwrap_or(iced::widget::image::Handle::from_rgba(0, 0, [0u8].as_slice()));
         iced::widget::column![
            iced::widget::text!("Keyframe: {}/{}", self.active_key_frame + 1, self.key_frames.len()),
            iced::widget::image(img).width(32).height(32),
            #[allow(
               clippy::cast_possible_truncation,
               clippy::cast_sign_loss,
               clippy::cast_precision_loss
            )]
            iced::widget::slider(0.0..=max_slider, self.active_key_frame as f64, |a: f64| {
               Message::KeyFrameChanged(a as usize)
            })
            .width(100),
            Self::make_str_input("Delta X", &self.cur_frame().delta_x_str, Message::DeltaXChanged,),
            Self::make_str_input("Delta Y", &self.cur_frame().delta_y_str, Message::DeltaYChanged,),
            Self::make_str_input(
               "Frame Length",
               &self.cur_frame().length_str,
               Message::FrameLengthChanged
            ),
            iced::widget::button("Load Image").on_press(Message::LoadKeyFrameImage),
            iced::widget::button("Remove Image").on_press(Message::RemoveKeyFrameImage),
            iced::widget::button("Delete Key Frame").on_press(Message::DeleteKeyFrame),
         ]
         .push(bottom_controls)
         .align_x(iced::Center)
         .padding(10)
         .spacing(10)
      };

      iced::widget::row![key_frame_controls, graphics_and_controls]
         .align_y(iced::Center)
         .spacing(10)
         .into()
   }

   fn make_str_input<'a>(
      name: &'a str,
      value: &'a str,
      to_gen: impl Fn(String) -> Message + 'a,
   ) -> iced::Element<'a, Message> {
      iced::widget::row![name, iced::widget::text_input(name, value).on_input(to_gen).width(100)]
         .align_y(iced::Center)
         .spacing(5)
         .into()
   }

   fn subscription(&self) -> iced::Subscription<Message> {
      if self.is_playing {
         iced::time::every(iced::time::Duration::from_millis(16)).map(|_| Message::Tick)
      } else {
         iced::Subscription::none()
      }
   }
}

impl iced::widget::canvas::Program<Message> for BattleAnimEditor {
   type State = ();

   fn draw(
      &self,
      _state: &Self::State,
      renderer: &iced::Renderer,
      _theme: &iced::Theme,
      bounds: iced::Rectangle,
      _cursor: iced::mouse::Cursor,
   ) -> Vec<iced::widget::canvas::Geometry> {
      const BASE_Y: u16 = 32;
      const PLAYER_X: u16 = 180;
      const ENEMY_LOCS: &[(u16, u16)] = &[
         (128, BASE_Y),
         (128, BASE_Y + 44),
         (88, BASE_Y),
         (88, BASE_Y + 44),
         (48, BASE_Y),
         (48, BASE_Y + 44),
         (8, BASE_Y),
         (8, BASE_Y + 44),
      ];
      const PLAYER_LOCS: &[(u16, u16)] = &[
         (PLAYER_X, BASE_Y),
         (PLAYER_X, BASE_Y + 20),
         (PLAYER_X, BASE_Y + 40),
         (PLAYER_X, BASE_Y + 60),
      ];
      const WIDTH: u16 = 240;
      const HEIGHT: u16 = 160;
      let mut frame = iced::widget::canvas::Frame::new(renderer, bounds.size());
      frame.fill_rectangle(
         iced::Point::new(0.0, 0.0),
         bounds.size(),
         iced::Color::from_rgb(self.red, self.green, self.blue),
      );
      let scale_x = (bounds.size().width / f32::from(WIDTH)).floor();
      let scale_y = (bounds.size().height / f32::from(HEIGHT)).floor();
      let scale = f32::min(scale_x, scale_y);
      if scale > 0.0 {
         const ANIM_SIZE: iced::Size = iced::Size::new(32.0, 32.0);
         const ENEMY_SIZE: iced::Size = iced::Size::new(32.0, 32.0);
         const PLAYER_SIZE: iced::Size = iced::Size::new(8.0, 16.0);
         let x_off = (bounds.size().width - f32::from(WIDTH) * scale) / 2.0;
         let y_off = (bounds.size().height - f32::from(HEIGHT) * scale) / 2.0;
         frame.stroke_rectangle(
            iced::Point::new(x_off, y_off),
            iced::Size::new(f32::from(WIDTH) * scale, f32::from(HEIGHT) * scale),
            iced::widget::canvas::Stroke::default().with_color(iced::Color::WHITE),
         );
         for (img, locs, size) in [
            (&self.enemy_sprite, ENEMY_LOCS, ENEMY_SIZE),
            (&self.player_sprite, PLAYER_LOCS, PLAYER_SIZE),
         ] {
            for (x, y) in locs {
               frame.draw_image(
                  iced::Rectangle::new(
                     iced::Point::new(x_off + f32::from(*x) * scale, y_off + f32::from(*y) * scale),
                     size * scale,
                  ),
                  iced::advanced::image::Image::new(img).filter_method(iced::advanced::image::FilterMethod::Nearest),
               );
            }
         }
         if self.is_playing && self.key_frames[0].image.is_some() {
            let locs: Vec<_> = if self.target_group {
               PLAYER_LOCS.iter().chain(ENEMY_LOCS.iter()).collect()
            } else {
               PLAYER_LOCS.iter().take(1).chain(ENEMY_LOCS.iter().take(1)).collect()
            };
            for (x, y) in locs {
               // This is dumb and inefficient but it's easy so whatever
               let (is_player, x_change_mult, x_off2, y_off2) = if PLAYER_LOCS.contains(&(*x, *y)) {
                  (true, -1.0, self.player_start_x, self.player_start_y)
               } else {
                  (false, 1.0, self.enemy_start_x, self.enemy_start_y)
               };
               let mut x = (f32::from(*x) + f32::from(x_off2)) * scale;
               let mut y = (f32::from(*y) + f32::from(y_off2)) * scale;
               let mut cur_frame_index = 0;
               let mut start_frame = 0;
               let mut final_img = if is_player {
                  self.key_frames[0].reversed_image.as_ref().unwrap()
               } else {
                  self.key_frames[0].image.as_ref().unwrap()
               };
               // This feels kinda gross; there might be a better way of doing it
               for frame_no in 0..self.cur_anim_frame {
                  let mut cur_frame = &self.key_frames[cur_frame_index];
                  if frame_no - start_frame >= cur_frame.length.into() {
                     cur_frame_index += 1;
                     start_frame += usize::from(cur_frame.length);
                     cur_frame = &self.key_frames[cur_frame_index];
                     if let Some(img) = &cur_frame.image {
                        final_img = if is_player {
                           cur_frame.reversed_image.as_ref().unwrap()
                        } else {
                           img
                        };
                     }
                  }
                  x += f32::from(cur_frame.delta_x) * x_change_mult * scale;
                  y += f32::from(cur_frame.delta_y) * scale;
               }
               frame.draw_image(
                  iced::Rectangle::new(iced::Point::new(x_off + x, y_off + y), ANIM_SIZE * scale),
                  iced::advanced::image::Image::new(final_img)
                     .filter_method(iced::advanced::image::FilterMethod::Nearest),
               );
            }
         }
         frame.fill_rectangle(
            iced::Point::new(x_off, y_off + (f32::from(HEIGHT) - 8.0 * 6.0) * scale),
            iced::Size::new(f32::from(WIDTH) * scale, 6.0 * 8.0 * scale),
            iced::Color::WHITE,
         );
      }
      vec![frame.into_geometry()]
   }
}
